#ifndef PROTOCOL_H
#define PROTOCOL_H

typedef enum {
    CMD_REGISTER,
    CMD_STORED,
    CMD_PUT,
    CMD_GET,
    CMD_LIST,
    CMD_INVALID
} cmd_type;

typedef struct {
    int fd;
    char buffer[MAX_CHUNK_LEN];     //contiene il messaggio ricevuto
    size_t len;                     //numero di byte validi in buffer (fino a \n)
} sock_conn;

ssize_t recv_line(sock_conn*, char*, size_t);
uint32_t validate_client(int, char*);
uint32_t control_remote_name(const char*);
uint32_t is_valid_name_char(u_char);
char* err_to_str(uint32_t);
int send_file(sock_conn*, const char*, ssize_t);
cmd_type get_command_type(const char*);

#endif