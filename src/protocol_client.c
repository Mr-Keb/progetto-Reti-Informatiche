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

uint32_t validate_client(int n_arg, char** args) {
    if (n_arg != 3 && n_arg != 5) {
        return ERR_BAD_REQUEST;
    }

    if ((strcmp(args[2], "put") || n_arg != 5) && (strcmp(args[2], "get") || n_arg != 5) && (strcmp(args[2], "list") || n_arg != 3)) {
        return ERR_BAD_REQUEST;
    }

    return OK;
}