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

char* err_to_str(errors_t err) {
    switch (err)
    {
    case ERR_BAD_REQUEST: return "ERR BAD_REQUEST";
    case ERR_INVALID_NAME: return "ERR INVALID_NAME";
    case ERR_INVALID_SIZE: return "ERR INVALID_SIZE";
    case ERR_INVALID_PORT: return "ERR INVALID_PORT";
    case ERR_NO_STORAGE: return "ERR NO_STORAGE";
    case ERR_FILE_EXISTS: return "ERR FILE_EXISTS";
    case ERR_NOT_FOUND: return "ERR NOT_FOUND";
    case ERR_IO: return "ERR IO";
    default: return "ERR BAD_REQUEST";
    }
}

int control_remote_name(const char* name) {
    if (strlen(name) < MIN_FILE_NAME || strlen(name) > MAX_FILE_NAME) {
        fprintf(stderr, "<remote_name> %s malformato\n", name);
        return -1;
    }


}