#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include "const.h"
#include "protocol.h"
#include "protocol_coordinator.h"

stg_des stgs[MAX_STORAGE] = {0};
uint32_t next_stg_id = 0;
uint32_t stg_in_mem = 0;

file_des files[MAX_FILE] = {0};
uint32_t files_in_mem = 0;

des_conn connections[FD_SETSIZE] = {0};

uint32_t validate_client(int n_arg, char** tokens) {
    //PUT <remote_name> <size>
    //GET <remote_name>
    //LIST

    if (strcmp(tokens[0], "PUT") == 0 && n_arg == 3) {
        uint32_t file_size;
        uint32_t err = control_remote_name(tokens[1]);
        if (err != OK) return err;
        if (parse_uint(tokens[2], MAX_FILE_SIZE, &file_size)) return ERR_INVALID_SIZE;
        
        //controllo se il file esiste già
        for (int i = 0; i < MAX_FILE; i++) {
            //file trovato
            if (files[i].active && strcmp(files[i].remote_name, tokens[1]) == 0) return ERR_FILE_EXISTS;
        }
        return OK;
    } else if (strcmp(tokens[0], "GET") == 0 && n_arg == 2) {
        uint32_t err = control_remote_name(tokens[1]);
        if (err != OK) return err;
        
        //controllo se il file esiste
        for (int i = 0; i < MAX_FILE; i++) {
            //file trovato
            if (files[i].active && strcmp(files[i].remote_name, tokens[1]) == 0) return OK;
        }
        return ERR_NOT_FOUND;
    } else if (strcmp(tokens[0], "LIST") == 0 && n_arg == 1) return OK;

    return ERR_BAD_REQUEST;
}

uint32_t validate_stored(char** args) {
    if (strcmp(args[0], "STORED") != 0) return ERR_BAD_REQUEST;
    uint32_t err = control_remote_name(args[1]);
    if (err != OK) return err;

    uint32_t file_size;
    if (parse_uint(args[2], MAX_FILE_SIZE, &file_size) != 0) return ERR_INVALID_SIZE;
    return OK;
}

int parse_storage_port(const char* buf, uint32_t* port) {
    uint32_t value;
    if (parse_uint(buf, MAX_PORT_NUM, &value) != 0 || value == 0) return -1;
    *port = value;
    return 0;
}

uint32_t accept_registration(const char* buf, uint32_t *port) {
    if (strncmp(buf, "REGISTER ", 9) != 0) return ERR_BAD_REQUEST;
    char port_str[16];
    size_t len = strlen(buf + 9);

    if (len < 2 || len >= sizeof(port_str) || buf[9 + len - 1] != '\n') return ERR_INVALID_PORT;

    memcpy(port_str, buf + 9, len - 1);
    port_str[len - 1] = '\0';

    if (parse_storage_port(port_str, port) != 0) return ERR_INVALID_PORT;

    return OK;
}

int prepare_cmd(des_conn* c, const char* command, ...) {
   if (!c || c->fd < 0 || c->active == 0) {
        fprintf(stderr, "Campi della connessione non validi\n");
        return -1;
    }

    va_list args;
    va_start(args, command);
    int len = vsnprintf(c->snd_buffer, sizeof(c->snd_buffer), command, args);
    va_end(args);
    
    if (len < 0 || (size_t)len >= sizeof(c->snd_buffer)) {
        fprintf(stderr, "Errore nella formazione del messaggio\n");
        return SEND_ERROR;
    }

    c->snd_len = (size_t)len;
    c->snd_off = 0;

    return SEND_COMPLETE;
}

int compare_files(const void* a, const void* b) {
    const file_des* fa = *(const file_des**)a;
    const file_des* fb = *(const file_des**)b;

    return strcmp(fa->remote_name, fb->remote_name);
}

int prepare_list(des_conn* c, size_t size) {
    c->snd_len = c->snd_off = 0;

    file_des* sorted_files[MAX_FILE];
    size_t n_files = 0;
    for (size_t i = 0; i < MAX_FILE; i++) {
        if (!files[i].active) continue;

        sorted_files[n_files++] = &files[i]; 
    }

    //ordino l'array e preparo la lista
    qsort(sorted_files, n_files, sizeof(file_des*), compare_files);

    int ret;
    if (c->list_next == 0) {
        //devo inviare la lista
        ret = snprintf(c->snd_buffer, size, "FILES %u\n", files_in_mem);
        if (ret < 0 || (size_t)ret >= size) {
            fprintf(stderr, "Errore nella formazione del messaggio\n");
            return SEND_ERROR;
        }
        c->snd_len += (size_t)ret;
    }

    while (c->list_next < n_files) {
        // formatto in un messaggio unico
        ret = snprintf(c->snd_buffer + c->snd_len, size - c->snd_len, "FILE %s %lu %u\n", sorted_files[c->list_next]->remote_name, sorted_files[c->list_next]->file_size, sorted_files[c->list_next]->stg_id);
        if (ret < 0) {
            fprintf(stderr, "Errore nella formazione del messaggio\n");
            return SEND_ERROR;
        } else if ((size_t)ret >= size - c->snd_len) break;     //prossimo file nel blocco successivo

        c->snd_len += (size_t)ret;
        c->list_next++;
    }

    if (c->list_next == n_files) {
        ret = snprintf(c->snd_buffer + c->snd_len, size - c->snd_len, "END\n");
        if (ret < 0 || (size_t)ret >= size - c->snd_len) {
            fprintf(stderr, "Errore nella formazione del messaggio\n");
            return SEND_ERROR;
        }
        c->snd_len += (size_t)ret;
        c->last_list_chunk = 1;
    }
    return SEND_COMPLETE;
}

int handle_send (des_conn* c) {
    if (c->snd_off >= c->snd_len) return SEND_COMPLETE;

    while (1) {
        int ret = send(c->fd, c->snd_buffer + c->snd_off, c->snd_len - c->snd_off, 0);
        if (ret == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) return SEND_INCOMPLETE;
            if (errno == EINTR) continue;
            if (errno == EPIPE) return SEND_CLOSED;
            return SEND_ERROR;
        } else if (ret == 0) return SEND_CLOSED;
        
        c->snd_off += (size_t)ret;

        if (c->snd_len == c->snd_off) {
            c->snd_len = c->snd_off = 0;
            return SEND_COMPLETE;
        }

        return SEND_INCOMPLETE;
    }
}

int accept_connection(int fd, struct sockaddr* new_addr, socklen_t* new_fd_len) {
    while (1) {
        //prova per la connessione di un'entità
        int new_fd = accept(fd, (struct sockaddr*) new_addr, new_fd_len);
        if (new_fd == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) return -1;
            if (errno == EINTR) continue;
            perror("accept in arrivo");
            return -2;
        }
        
        if (new_fd >= FD_SETSIZE) {
            close(new_fd);
            return -2;
        }
        //estraggo i flag del socket
        int flags = fcntl(new_fd, F_GETFL, 0);
        if (flags == -1) {
            perror("fcntl F_GETFL");
            close(new_fd);
            return -2;
        } 
        //imposto il socket come non bloccante insieme ai flag di prima
        if (fcntl(new_fd, F_SETFL, flags | O_NONBLOCK) == -1) {
            perror("fcntl F_SETFL");
            close(new_fd);
            return -2;
        }

        return new_fd;
    }
}

void close_connection(des_conn* c) {
    //cerco nella lista degli storage il fd, in caso rimuovo da lì
    for (int i = 0; i < MAX_STORAGE; i++) {
        if (!stgs[i].active) continue;

        //trovo storage attivi, chiudo quello corrispondente
        if (stgs[i].fd == c->fd) {
            stgs[i].active = 0;
            for (int j = 0; j < stgs[i].indexes; j++) {
                files[stgs[i].file_indexes[j]].active = 0;
                files_in_mem--;
            }

            stgs[i].indexes = 0;
            stg_in_mem--;
        }
    }

    //il fd non si riferisce ad uno storage, chiudo normalmente il file
    c->active = 0;
    close(c->fd);
}

int extract_message(des_conn* c, char* buf, size_t size) {
    //controllo per messaggi già in memoria
    char* mark = memchr(c->rec_buffer, '\n', c->rec_len);
    //nessun messaggio completo in memoria
    if (mark == NULL) return RECV_INCOMPLETE;

    //trovato carattere '\n', aggiorno i buffer e restituisco 0
    size_t mess_len = (size_t)(mark - c->rec_buffer) + 1;
    //ho avuto un errore grave
    if (mess_len >= size) return RECV_ERROR;

    memcpy(buf, c->rec_buffer, mess_len);
    buf[mess_len] = '\0';

    //sposto all'inizio i byte dopo il messaggio completo
    size_t rem_bytes = c->rec_len - mess_len;
    memmove(c->rec_buffer, mark + 1, rem_bytes);
    c->rec_len = rem_bytes;
    return RECV_COMPLETE;
}

//funzione che permette al coordinator di ricevere messaggi, controllare se sono completi e non bloccarsi
//dovrà mantenere nel buffer della connessione i caratteri ricevuti
int recv_nonblock(des_conn* c, char* buf, size_t size) {
    int res = extract_message(c, buf, size);
    if (res == RECV_COMPLETE) return res; //messaggio pronto all'uso, già in buf
    else if (res == RECV_ERROR) return res; //errore greave, gestire

    //controllo di avere spazio nel buffer
    if (c->rec_len >= sizeof(c->rec_buffer)) return RECV_ERROR;

    //nessun messaggio intero nel buffer, eseguo una recv ed estraggo
    res = recv(c->fd, c->rec_buffer + c->rec_len, sizeof(c->rec_buffer) - c->rec_len, 0);
    if (res == -1) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) return RECV_INCOMPLETE;
        if (errno == EINTR) return RECV_INCOMPLETE;
        return RECV_ERROR;  //errore grave
    } else if (res == 0) return RECV_CLOSED;

    c->rec_len += (size_t)res;
    return extract_message(c, buf, size);
}

//funzione per il controllo di messaggi non gestiti
int has_mess(des_conn* c, char* buf, size_t size) {
    return extract_message(c, buf, size);
}

int inserisci_in_memoria(des_conn* c, const char* name, size_t size) {
    for (size_t i = 0; i < MAX_STORAGE; i++) {
        if (stgs[i].fd != c->fd || !stgs[i].active) continue;
        if (files_in_mem >= MAX_FILE) break;

        //trovo il prossimo indice di file da registrare
        int global_index = -1;
        for (int j = 0; j < MAX_FILE; j++) {
            if (!files[j].active) {
                global_index = j;
                break;
            }
        }

        //storage trovato correttamente, aggiorno files
        files[global_index].active = 1;
        files[global_index].stg_id = stgs[i].id;
        files[global_index].file_size = size;
        strcpy(files[global_index].remote_name, name);
        
        //aggiorno stgs
        stgs[i].file_indexes[stgs[i].indexes++] = global_index;
        files_in_mem++;
        return 0;
    }

    return -1;
}