#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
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

int send_cmd(des_conn* c, char* command, size_t len) {
    if (!c || c->fd < 0 || c->active == 0) {
        fprintf(stderr, "Campi della connessione non validi\n");
        return -1;
    }
    if (len > MAX_LINE_LEN) {
        fprintf(stderr, "Lunghezza del messaggio non valida\n");    
        return -1;
    }

    int l = snprintf(c->snd_buffer, MAX_LINE_LEN, "%s\n", command);
    if (l < 0 || (size_t)l >= MAX_LINE_LEN) {
        fprintf(stderr, "errore nella formattazione della stringa\n");
        return -1;
    }
    c->snd_len = l;

    size_t sent = 0;
    while (sent < (size_t)l) {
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