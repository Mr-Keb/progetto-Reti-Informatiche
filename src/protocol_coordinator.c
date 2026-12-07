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
#include "protocol_coordinator.h"

stg_des stgs[MAX_STORAGE];
uint32_t next_stg_id = 0;
uint32_t stg_in_mem = 0;

file_des files[MAX_FILE];
uint32_t files_in_mem = 0;

int parse_storage_port(const char* buf, uint32_t* port) {
    if (sscanf(buf, "%u", port) != 1) return -1;
    if (*port < 1 || *port > 65535) return -1;
    return 0;
}

uint32_t accept_registration(const char* buf) {
    uint32_t port = 0;
    if (strncmp(buf, "REGISTER ", 9) != 0) return ERR_BAD_REQUEST;
    if (parse_storage_port(buf + 9, &port) != 0) return ERR_INVALID_PORT;
    return OK;
}

int send_registered(int fd) {
    char msg[MAX_CHUNK_LEN];
    int len = snprintf(msg, MAX_CHUNK_LEN, "REGISTERED %u", ++next_stg_id);

    if (len < 0 || len >= MAX_CHUNK_LEN) {
        fprintf(stderr, "Errore nella formazione del messaggio\n");
        return -1;
    }

    int ret = send(fd, msg, len, 0);
    if (ret == -1) {
        perror("Errore nella send");
        return -1;
    } else if (ret == 0) {
        fprintf(stderr, "Socket dello storage chiuso precocemente\n");
        return -1;
    }

    return 0;
}

int send_list(int sock_fd) {
    char buffer[MAX_CHUNK_LEN];
    int len = snprintf(buffer, MAX_CHUNK_LEN, "FILES %u\n", files_in_mem);

    if (len < 0 || len >= MAX_CHUNK_LEN) {
        fprintf(stderr, "Errore nella formazione del messaggio\n");
        return -1;
    }

    int ret = send(sock_fd, buffer, len, 0);
    if (ret == -1) {
        perror("send del primo messaggio");
        return -1;
    } else if (ret == 0) {
        fprintf(stderr, "Socket client chiuso prematuramente\n");
        return -1;
    }

    for (size_t i = 0; i < files_in_mem; i++) {
        len = snprintf(buffer, MAX_CHUNK_LEN, "FILE %s %lu %u\n", files[i].remote_name, files[i].file_size, files[i].stg_id);
        if (len < 0 || len >= MAX_CHUNK_LEN) {
            fprintf(stderr, "Errore nella formazione del messaggio\n");
            return -1;
        }

        ret = send(sock_fd, buffer, len, 0);
        if (ret == -1) {
            perror("send del primo messaggio");
            return -1;
        } else if (ret == 0) {
            fprintf(stderr, "Socket client chiuso prematuramente\n");
            return -1;
        }
    }

    return 0;
}