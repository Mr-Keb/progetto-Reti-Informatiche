#ifndef PROTOCOL_H
#define PROTOCOL_H

typedef enum {
    CMD_REGISTER,
    CMD_STORED,
    CMD_PUT,
    CMD_GET,
    CMD_LIST,
    CMD_UPLOAD,
    CMD_DOWNLOAD,
    CMD_REGISTERED,
    CMD_ACK,
    CMD_INVALID
} cmd_type;

typedef struct {
    int fd;
    int active;                         //indica se la connessione è attiva
    
    //campi usati dallo storage
    int is_storage;
    int in_mem;                         //indica se uno storage è già in memoria
    uint32_t pending_port;              //porta da usare in caso fosse storage

    //campi usati dal client per list
    size_t list_next;
    int list_active;
    int last_list_chunk;

    //campi comuni
    //ricezione
    char rec_buffer[MAX_LINE_LEN];      //contiene il messaggio ricevuto
    size_t rec_len;                     //byte validi in rec_buffer

    //invio
    char snd_buffer[MAX_LINE_LEN];      //messaggio da inviare
    size_t snd_len;                     //byte validi in snd_buffer
    size_t snd_off;                     //offset del buffer di invio
} des_conn;

int parse_uint(const char*, uint32_t, uint32_t*);
void des_conn_init(des_conn*, int);
int send_cmd(des_conn*, const char*, ...) __attribute__((format(printf, 2, 3)));
int recv_exact(des_conn*, void*, size_t);
ssize_t recv_line(des_conn*, char*, size_t);
ssize_t send_all(des_conn*);
uint32_t control_remote_name(const char*);
uint32_t is_valid_name_char(u_char);
char* err_to_str(uint32_t);
uint32_t send_file(des_conn*, const char*, ssize_t);
uint32_t recv_file(des_conn*,const char*, const char*, size_t);
int split_message(char*, char**);
cmd_type get_command_type(const char*);

#endif