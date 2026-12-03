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
    uint32_t id;
    uint32_t port;
} stg_des;

int parse_storage_port(const char*, uint32_t*);
int accept_registration(const char*);
cmd_type get_command_type(const char*);

#endif