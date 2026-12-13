#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <stdarg.h>
#include <errno.h>
#include "const.h"
#include "protocol.h"
#include "protocol_client.h"

uint32_t validate_client(int n_arg, char** args) {
    if (n_arg != 3 && n_arg != 5) {
        fprintf(stderr, "Numero scorretto di argomenti per il comando: %d\n", n_arg);
        return ERR_BAD_REQUEST;
    }

    if ((strcmp(args[2], "put") || n_arg != 5) && (strcmp(args[2], "get") || n_arg != 5) && (strcmp(args[2], "list") || n_arg != 3)) {
        fprintf(stderr, "Comando non riconosciuto o numero di argomenti scorretto\n");
        return ERR_BAD_REQUEST;
    }

    return OK;
}

int send_cmd(des_conn* c, const char* command, ...) {
    if (!c || c->fd < 0 || c->active == 0) {
        fprintf(stderr, "Campi della connessione non validi\n");
        return -1;
    }
    
    char cmd[MAX_LINE_LEN];
    va_list args;
    va_start(args, command);
    int n = vsnprintf(cmd, sizeof(cmd), command, args);
    va_end(args);

    if (n < 0 || (size_t)n >= sizeof(cmd)) {
        fprintf(stderr, "errore nella formattazione della stringa\n");
        return -1;
    }

    strcpy(c->snd_buffer, cmd);    
    c->snd_len = n;
    
    size_t sent = 0;
    while (sent < (size_t)n) {
        int ret = send(c->fd, c->snd_buffer + sent, c->snd_len - sent, 0);
        if (ret == -1) {
            if (errno == EINTR) continue;
            perror("errore nella send");
            return -1;
        } else if (ret == 0) {
            fprintf(stderr, "Socket chiuso prematuramente\n");
            return -1;
        }

        sent += (size_t)ret;
    }

    return 0;
}

//ha come valore di ritorno la size del file se è ammissibile
int get_file_stats(char* path, char* name) {
    uint32_t err = control_remote_name(name);
    if (err != OK) {
        fprintf(stderr, "Nome del file non valido\n");
        return -1;
    }
    //ricavo le statistiche
    struct stat st;
    if (stat(path, &st) == -1 || !S_ISREG(st.st_mode)) {
        perror("stat");
        return -1;
    }
    //controllo la grandezza
    if (st.st_size > MAX_FILE_SIZE) {
        fprintf(stderr, "File troppo grande per l'invio\n");
        return -1;
    }
    //se tutto ok restituisco la size
    return st.st_size;
}