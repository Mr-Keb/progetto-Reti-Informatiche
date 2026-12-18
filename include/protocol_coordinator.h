#ifndef PROTOCOL_COORDINATOR_H
#define PROTOCOL_COORDINATOR_H

typedef struct {
    char remote_name[MAX_FILE_NAME + 1];
    uint32_t stg_id;
    size_t file_size;
    int active;                 //indica se il file è attivo
} file_des;

typedef struct {
    int fd;
    uint8_t active;
    uint32_t id;
    uint32_t port;
    int file_indexes[MAX_FILE]; //indici di file registrati
    int indexes;                //conto di quanti indici ho registrato
} stg_des;

typedef enum {
    RECV_COMPLETE   = 0,
    RECV_INCOMPLETE = -1,
    RECV_ERROR      = -2,
    RECV_CLOSED     = -3
} recv_errors;

typedef enum {
    SEND_COMPLETE   = 0,
    SEND_INCOMPLETE = -1,
    SEND_ERROR      = -2,
    SEND_CLOSED     = -3
} send_errors;

extern stg_des stgs[MAX_STORAGE];           //array di storage che può gestire un coordinatore
extern uint32_t next_stg_id;
extern uint32_t stg_in_mem;

extern file_des files[MAX_FILE];            //array di file che possono essere gestiti da uno storage
extern uint32_t files_in_mem;

//indicizzato per fd di socket
extern des_conn connections[FD_SETSIZE];    //array di connessioni ai socket

uint32_t validate_client(int, char**);
int parse_storage_port(const char*, uint32_t*);
uint32_t accept_registration(const char*, uint32_t*);
uint32_t validate_stored(char**);
int prepare_cmd(des_conn*, const char*, ...) __attribute__((format(printf, 2, 3)));
int prepare_list(des_conn*, size_t);
int handle_send(des_conn*);
int accept_connection(int, struct sockaddr*, socklen_t*);
void close_connection(des_conn*);
int recv_nonblock(des_conn*, char*, size_t);
int has_mess(des_conn*, char*, size_t);
int inserisci_in_memoria(des_conn*, const char*, size_t);

#endif