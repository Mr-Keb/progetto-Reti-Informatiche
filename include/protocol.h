#ifndef PROTOCOL_H
#define PROTOCOL_H

typedef enum {
    OK = 0,
    ERR_BAD_REQUEST,
    ERR_INVALID_NAME,
    ERR_INVALID_SIZE,
    ERR_INVALID_PORT,
    ERR_NO_STORAGE,
    ERR_FILE_EXISTS,
    ERR_NOT_FOUND,
    ERR_IO
} errors_t;

const char* err_to_str(errors_t);

#endif