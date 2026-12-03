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

stg_des stgs[MAX_STORAGE];      //array di storage che può gestire un coordinatore
file_des files[MAX_FILE];       //array di file che possono essere gestiti da uno storage

uint32_t next_stg_id = 0;

int parse_storage_port(const char* buf, uint32_t* port) {
    if (sscanf(buf, "%u", port) != 1) {
        return -1;
    }

    return 0;
}

int accept_registration(const char* buf) {
    uint32_t port = 0;

    if (strncmp(buf, "REGISTER ", 9) != 0 || parse_storage_port(buf + 9, &port) != 0) {
        return -1;
    }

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