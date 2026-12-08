#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include "const.h"
#include "protocol.h"
#include "protocol_client.h"

int send_cmd_list(des_conn* c, char* command, size_t len) {
    if (!c || c->fd < 0 || c->active == 0) {
        fprintf(stderr, "Campi della connessione non validi\n");
        return -1;
    }
    if (len > MAX_LINE_LEN) {
        fprintf(stderr, "Lunghezza del messaggio non valida\n");    
        return -1;
    }

    int l = snprintf(c->snd_buffer, MAX_LINE_LEN, "%s\n", command);
    if (l < 0 || l > MAX_LINE_LEN) {
        fprintf(stderr, "errore nella formattazione della stringa\n");
        return -1;
    }
    c->snd_len = l;

    int ret = send(c->fd, c->snd_buffer, c->snd_len, 0);
    if (ret == -1) {
        perror("errore nella send");
        return -1;
    } else if (ret == 0) {
        fprintf(stderr, "Socket chiuso prematuramente\n");
        return -1;
    }

    return 0;
}