#ifndef PROTOCOL_COORDINATOR_H
#define PROTOCOL_COORDINATOR_H

typedef struct {
    char remote_name[MAX_FILE_NAME + 1];
    uint32_t stg_id;
    size_t file_size;
} file_des;

typedef struct {
    int fd;
    uint8_t active;
    uint32_t id;
    uint32_t port;
} stg_des;

extern stg_des stgs[MAX_STORAGE];           //array di storage che può gestire un coordinatore
extern uint32_t next_stg_id;
extern uint32_t stg_in_mem;

extern file_des files[MAX_FILE];            //array di file che possono essere gestiti da uno storage
extern uint32_t files_in_mem;

//indicizzato per fd di socket
extern des_conn connections[FD_SETSIZE];    //array di connessioni ai socket

int parse_storage_port(const char*, uint32_t*);
uint32_t accept_registration(const char*);
int send_registered(int);
int send_list(int);

#endif