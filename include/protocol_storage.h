#ifndef PROTOCOL_STORAGE_H
#define PROTOCOL_STORAGE_H

#define MAXCONN 16

typedef struct {
    char remote_name[MAX_FILE_NAME + 1];
    size_t file_size;
    int active;                 //indica se il file è presente nello storage
} file_des;

extern int n_files;
extern file_des files[MAX_FILE];

int directory_validator(const char*);
int is_part(const char*);
void clean_directory(const char*);
int parse_storage_id(const char*, uint32_t*);
int validate_registration(const char*);
int accept_connection(int, struct sockaddr_in*, socklen_t*);
uint32_t validate_client(int, char**);
uint32_t find_file_size(const char*, size_t*);

#endif