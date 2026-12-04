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

uint32_t next_stg_id = 0;
uint32_t stg_in_mem = 0;

stg_des stgs[MAX_STORAGE];
file_des files[MAX_FILE];

int parse_storage_port(const char* buf, uint32_t* port) {
    if (sscanf(buf, "%u", port) != 1) return -1;
    if (*port < 1 || *port > 65535) return -1;
    return 0;
}

int accept_registration(const char* buf) {
    uint32_t port = 0;
    if (strncmp(buf, "REGISTER ", 9) != 0) return -1;
    if (parse_storage_port(buf + 9, &port) != 0) return -2;
    return 0;
}

cmd_type get_command_type(const char* buf) {
    if (strncmp(buf, "REGISTER ", 9) == 0) return CMD_REGISTER;
    if (strncmp(buf, "STORED ", 7) == 0) return CMD_STORED;
    if (strncmp(buf, "GET ", 4) == 0) return CMD_GET;
    if (strncmp(buf, "PUT ", 4) == 0) return CMD_PUT;
    if (strncmp(buf, "LIST ", 5) == 0) return CMD_LIST;

    return CMD_INVALID;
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