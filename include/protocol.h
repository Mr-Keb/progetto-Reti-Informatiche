#ifndef PROTOCOL_H
#define PROTOCOL_H

typedef enum {
    OK = 0,
    ERR_BAD_REQUEST = 1,
    ERR_INVALID_NAME = 2,
    ERR_INVALID_SIZE = 3,
    ERR_INVALID_PORT = 4,
    ERR_NO_STORAGE = 5,
    ERR_FILE_EXISTS = 6,
    ERR_NOT_FOUND = 7,
    ERR_IO = 8
} errors_t;

char* err_to_str(errors_t);
int control_remote_name(const char*);

#endif