#define ADDR "127.0.0.1"

#define MIN_FILE_SIZE   0
#define MAX_FILE_SIZE   10485760
#define MIN_FILE_NAME   1
#define MAX_FILE_NAME   64
#define MAX_ROW_LEN     512
#define MAX_PKT_LEN     4096

#define MIN_PORT_NUM    1
#define MAX_PORT_NUM    65535

#define BAD_REQUEST     1
#define INVALID_SIZE    2
#define INVALID_PORT    3
#define INVALID_NAME    4
#define FILE_EXISTS     5
#define NO_STORAGE      6
#define NOT_FOUND       7
#define IO              8

//in caso di implementazione statica
#define MAX_STORAGE     16
#define MAX_FILE        1024

typedef struct sockaddr_in sockaddr_in;
typedef struct sockaddr sockaddr;