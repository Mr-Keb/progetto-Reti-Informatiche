#ifndef PROTOCOL_COORDINATOR_H
#define PROTOCOL_COORDINATOR_H

typedef enum {
    CMD_REGISTER,
    CMD_STORED,
    CMD_PUT,
    CMD_GET,
    CMD_LIST,
    CMD_INVALID
} cmd_type;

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

extern stg_des stgs[MAX_STORAGE];      //array di storage che può gestire un coordinatore
extern file_des files[MAX_FILE];       //array di file che possono essere gestiti da uno storage

extern uint32_t next_stg_id;
extern uint32_t stg_in_mem;


int parse_storage_port(const char*, uint32_t*);
int accept_registration(const char*);
cmd_type get_command_type(const char*);
int send_registered(int);

#endif