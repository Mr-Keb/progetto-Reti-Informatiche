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

char* err_to_str(uint32_t err) {
    switch (err) {
        case OK:                return "OK";
        case ERR_BAD_REQUEST:   return "ERR BAD_REQUEST";
        case ERR_INVALID_NAME:  return "ERR INVALID_NAME";
        case ERR_INVALID_SIZE:  return "ERR INVALID_SIZE";
        case ERR_INVALID_PORT:  return "ERR INVALID_PORT";
        case ERR_NO_STORAGE:    return "ERR NO_STORAGE";
        case ERR_FILE_EXISTS:   return "ERR FILE_EXISTS";
        case ERR_NOT_FOUND:     return "ERR NOT_FOUND";
        case ERR_IO:            return "ERR IO";
    }

    return "UNKNOWN ERROR";
}

uint32_t is_valid_name_char(u_char c) {
    return (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') ||
           c == '.' || c == '_' || c == '-';
}

uint32_t control_remote_name(const char* name) {
    size_t len = strlen(name);

    if (strlen(name) < MIN_FILE_NAME || strlen(name) > MAX_FILE_NAME) {
        return ERR_INVALID_NAME;
    }

    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        return ERR_INVALID_NAME;
    }

    for (size_t i = 0; i < len; i++) {
        if(!is_valid_name_char((unsigned char) name[i])) {
            return ERR_INVALID_NAME;
        }
    }

    if (len >= 5 && strcmp(name + (len - 5), ".part") == 0) {
        return ERR_INVALID_NAME;
    }

    return OK;
}

uint32_t validate_client(int n_arg, char** args) {
    if (n_arg != 3 && n_arg != 5) {
        fprintf(stderr, "Numero scorretto di argomenti per il comando: %s\n", args[2]);
        return ERR_BAD_REQUEST;
    }

    if ((strcmp(args[2], "put") || n_arg != 5) && (strcmp(args[2], "get") || n_arg != 5) && (strcmp(args[2], "list") || n_arg != 3)) {
        fprintf(stderr, "Comando non riconosciuto o numero di argomenti scorretto\n");
        return ERR_BAD_REQUEST;
    }

    return OK;
}

