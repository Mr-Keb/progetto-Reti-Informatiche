#ifndef UTILITY_H
#define UTILITY_H

#define ADDR                "127.0.0.1"

#define MIN_FILE_SIZE       0
#define MIN_FILE_NAME       1
#define MAX_ARGS            5
#define MAX_FILE_NAME       64
#define MAX_LINE_LEN        512
#define MAX_CHUNK_LEN       4096
#define MAX_FILE_SIZE       10485760

#define MIN_PORT_NUM        1
#define MAX_PORT_NUM        65535

//in caso di implementazione statica
#define MAX_STORAGE         16
#define MAX_FILE            1024

#define VALID_CHARS         "[ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-]+"

#define OK                  0
#define ERR_BAD_REQUEST     1
#define ERR_INVALID_NAME    2
#define ERR_INVALID_SIZE    3
#define ERR_INVALID_PORT    4
#define ERR_NO_STORAGE      5
#define ERR_FILE_EXISTS     6
#define ERR_NOT_FOUND       7
#define ERR_IO              8

#endif