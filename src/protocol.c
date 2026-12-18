#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <stdarg.h>
#include <fcntl.h>
#include "const.h"
#include "protocol.h"

char* err_to_str(uint32_t err) {
    switch (err) {
        case OK:                return "OK\n";
        case ERR_BAD_REQUEST:   return "ERR BAD_REQUEST\n";
        case ERR_INVALID_NAME:  return "ERR INVALID_NAME\n";
        case ERR_INVALID_SIZE:  return "ERR INVALID_SIZE\n";
        case ERR_INVALID_PORT:  return "ERR INVALID_PORT\n";
        case ERR_NO_STORAGE:    return "ERR NO_STORAGE\n";
        case ERR_FILE_EXISTS:   return "ERR FILE_EXISTS\n";
        case ERR_NOT_FOUND:     return "ERR NOT_FOUND\n";
        case ERR_IO:            return "ERR IO\n";
    }

    return "UNKNOWN ERROR";
}

int parse_uint(const char* str, uint32_t max, uint32_t* result) {
    if (str == NULL || result == NULL || *str == '\0') return -1;

    // Accetto esclusivamente cifre decimali
    for (const char* p = str; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') return -1;
    }

    errno = 0;
    char* endptr;
    unsigned long long value = strtoull(str, &endptr, 10);
    if (errno == ERANGE || *endptr != '\0' || value > max) return -1;

    *result = (uint64_t)value;
    return 0;
}

ssize_t send_all(des_conn* c) {
    while (c->snd_off < c->snd_len) {
        int ret = send(c->fd, c->snd_buffer + c->snd_off, c->snd_len - c->snd_off, 0);
        if (ret == -1) {
            if (errno == EINTR) continue;
            return -1;
        } else if (ret == 0) return -1;
        
        c->snd_off += (size_t)ret;
    }

    c->snd_off = c->snd_len = 0;
    return 0;
}

int send_cmd(des_conn* c, const char* command, ...) {
    if (!c || c->fd < 0 || c->active == 0) {
        fprintf(stderr, "Campi della connessione non validi\n");
        return -1;
    }

    va_list args;
    va_start(args, command);
    int n = vsnprintf(c->snd_buffer, sizeof(c->snd_buffer), command, args);
    va_end(args);

    if (n < 0 || (size_t)n >= sizeof(c->snd_buffer)) {
        fprintf(stderr, "errore nella formattazione della stringa\n");
        return -1;
    }
    
    c->snd_len = n;
    
    ssize_t r = send_all(c);
    if (r == -1) {
        fprintf(stderr, "errore nell'invio del comando\n");
        return -1;
    }

    return 0;
}

void des_conn_init(des_conn* c, int fd) {
    //associo il socket ad una connessione
    c->fd = fd;
    c->active = 1;
    c->is_storage = 0;
    c->pending_port = 0;
    c->list_next = 0;
    c->list_active = 0;
    c->last_list_chunk = 0;
    c->in_mem = 0;
    c->rec_len = 0;
    c->snd_len = 0;
    c->snd_off = 0;
}

int recv_exact(des_conn* c, void* buffer, size_t size) {
    if (!c || !c->active || c->fd < 0 || !buffer)
        return -1;

    char* dest = buffer;
    size_t received = 0;

    // 1. Consumo prima i byte già presenti nel buffer
    if (c->rec_len > 0) {
        size_t take = c->rec_len < size ? c->rec_len : size;

        memcpy(dest, c->rec_buffer, take);
        c->rec_len -= take;
        memmove(c->rec_buffer, c->rec_buffer + take, c->rec_len);
        received += take;
    }

    // 2. Ricevo dal socket solamente i byte mancanti
    while (received < size) {
        ssize_t ret = recv(c->fd, dest + received, size - received, 0);

        if (ret == -1) {
            if (errno == EINTR)
                continue;

            perror("recv");
            return -1;
        } else if (ret == 0) {
            fprintf(stderr, "Connessione chiusa durante la ricezione\n");
            return -1;
        }

        received += (size_t)ret;
    }

    return 0;
}

//verrà usato da client e storage per attendere i messagi da parte del coordinator e per la comunicazione tra loro
ssize_t recv_line(des_conn* s, char* buffer, size_t max_len) {
    while (1) {
        //controllo che nel buffer ci sia il carattere '\n'
        char* c = memchr(s->rec_buffer, '\n', s->rec_len);
        if (c != NULL) {
            //ho ricevuto almeno un messaggio intero, ricordo la lunghezza includendo '\n'
            ssize_t line_len = (c - s->rec_buffer) + 1;
            if (line_len >= (ssize_t)max_len) return -1;

            //scrivo il messaggio fino a \n nel buffer di uscita
            memcpy(buffer, s->rec_buffer, line_len);
            buffer[line_len] = '\0';

            //sposto in cima la buffer i byte da conservare per il prossimo messaggio, successivi a '\n'
            s->rec_len -= line_len;
            memmove(s->rec_buffer, s->rec_buffer + line_len, s->rec_len);
            return 0;
        }

        //nessun '\n' trovato, se il buffer è già pieno la riga è troppo lunga
        // devo ricevere altri byte
        size_t available = sizeof(s->rec_buffer) - s->rec_len;

        if (available == 0) {
            fprintf(stderr, "Buffer di ricezione pieno senza newline\n");
            return -1;
        }

        ssize_t ret = recv(s->fd, s->rec_buffer + s->rec_len, available, 0);

        if (ret == -1) {
            if (errno == EINTR)
                continue;

            perror("recv");
            return -1;
        }

        if (ret == 0) return -1;
        s->rec_len += (size_t)ret;
    }
}

uint32_t is_valid_name_char(u_char c) {
    return (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') ||
           c == '.' || c == '_' || c == '-';
}

uint32_t control_remote_name(const char* name) {
    size_t len = strlen(name);

    if (strlen(name) < MIN_FILE_NAME || strlen(name) > MAX_FILE_NAME) return ERR_INVALID_NAME;
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) return ERR_INVALID_NAME;
    if (strstr(name, "..") != NULL) return ERR_INVALID_NAME;

    for (size_t i = 0; i < len; i++) {
        if(!is_valid_name_char((unsigned char) name[i])) return ERR_INVALID_NAME;
    }

    if (len >= 5 && strcmp(name + (len - 5), ".part") == 0) return ERR_INVALID_NAME;

    return OK;
}

//invia tutto il file in chunk da 4KB
uint32_t send_file(des_conn* s, const char* path, ssize_t size) {
    if (!s || s->fd < 0) return ERR_IO;
    if (size > MAX_FILE_SIZE) return ERR_INVALID_SIZE;

    struct stat st;

    int file_fd = open(path, O_RDONLY);
    if (file_fd == -1) {
        perror("open");
        return ERR_NOT_FOUND;
    }

    if (fstat(file_fd, &st) == -1 || S_ISREG(st.st_mode) == 0) {
        close(file_fd);
        return ERR_NOT_FOUND;
    }

    if (st.st_size < size || st.st_size > size) {
        close(file_fd);
        return ERR_INVALID_SIZE;
    }

    char buffer[MAX_CHUNK_LEN];
    size_t total_sent = 0;
    while (total_sent < (size_t)size) {
        size_t to_read = MAX_CHUNK_LEN;
        if (size - total_sent < to_read) to_read = size - total_sent;

        ssize_t n = read(file_fd, buffer, to_read);
        if (n == -1 || n == 0) {
            close(file_fd);
            return ERR_IO;
        }

        //ciclo interno per inviare 4KB
        size_t chunk_sent = 0;
        while (chunk_sent < (size_t)n) {
            ssize_t ret = send(s->fd, buffer + chunk_sent, (size_t)n - chunk_sent, 0);
            if (ret <= 0) {
                close(file_fd);
                return ERR_IO;
            }

            chunk_sent += ret;
        }

        total_sent += chunk_sent;
    }

    close(file_fd);
    return OK;
}

uint32_t recv_file(des_conn* c, const char* path, const char* name, size_t size) {
    if (!c || !c->active || c->fd < 0) return ERR_IO;
    
    //controlli potrebbero essere ridondanti, valuto se toglierli
    if (size > MAX_FILE_SIZE) return ERR_INVALID_SIZE;

    uint32_t v = control_remote_name(name);
    if (v != OK) return v;

    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd == -1) {
        perror("open");
        return ERR_IO;
    }

    size_t recvd = 0;
    char buffer[MAX_CHUNK_LEN];
    while (recvd < size) {
        size_t remaining = size - recvd;
        size_t to_write = (remaining < sizeof(buffer)) ? remaining : sizeof(buffer);

        //voglio ricevere esattamente to_write byte
        if (recv_exact(c, buffer, to_write) == -1) {
            close(fd);
            return ERR_IO;
        }

        //scrivo tutti i byte ricevuti
        size_t written = 0;
        while (written < to_write) {
            ssize_t ret = write(fd, buffer + written, to_write - written);
            if (ret == -1) {
                if (errno == EINTR)
                    continue;

                perror("write");
                close(fd);
                return ERR_IO;
            } else if (ret == 0) {
                close(fd);
                return ERR_IO;
            }
            written += (size_t)ret;
        }

        recvd += to_write;
    }

    //chiudo il fd e rinomino il file
    close(fd);
    char final_path[512];
    strcpy(final_path, path);
    final_path[strlen(path) - 5] = '\0';
    if (rename(path, final_path) != 0) {
        perror("rename");
        return ERR_IO;
    }

    return OK;
}

int split_message(char* buf, char** args) {
    if (buf == NULL || args == NULL) return -1;
    if (strlen(buf) == 0) return -1;        //stringa vuota
    if (buf[strlen(buf) - 1] != '\n') return -1;    //manca carattere a capo
    buf[strlen(buf) - 1] = '\0';
    if (buf[0] == '\0' || buf[0] == ' ') return -1;

    int argc = 0;
    char* p = buf;
    while (*p != '\0') {
        if (*p == '\t' || *p == '\r') return -1;
        if (argc >= MAX_ARGS) return -1;
        //inserisco la stringa in una locazione di args
        args[argc++] = p;

        //avanzo fino a spazio o fine
        while (*p != '\0' && *p != ' ') {
            if (*p == '\t' || *p == '\r' || *p == '\n') return -1;
            p++;
        }

        if (*p == '\0') break;
        
        //sostituisco spazio con terminatore
        *p = '\0';
        p++;

        //rifiuto doppi spazi
        if (*p == ' ' || *p == '\0') return -1;
    }
    
    return argc;
}

cmd_type get_command_type(const char* buf) {
    if (strcmp(buf, "REGISTERED") == 0) return CMD_REGISTERED;
    if (strcmp(buf, "REGISTER") == 0) return CMD_REGISTER;
    if (strcmp(buf, "STORED") == 0) return CMD_STORED;
    if (strcmp(buf, "GET") == 0 || strncmp(buf, "get", 3) == 0) return CMD_GET;
    if (strcmp(buf, "PUT") == 0 || strncmp(buf, "put", 3) == 0) return CMD_PUT;
    if (strcmp(buf, "LIST") == 0 || strncmp(buf, "list", 4) == 0) return CMD_LIST;
    if (strcmp(buf, "UPLOAD") == 0) return CMD_UPLOAD;
    if (strcmp(buf, "DOWNLOAD") == 0) return CMD_DOWNLOAD;
    if (strcmp(buf, "ACK") == 0) return CMD_ACK;

    return CMD_INVALID;
}