#ifndef PROTOCOL_STORAGE_H
#define PROTOCOL_STORAGE_H

#define MAXCONN 16

int directory_validator(const char*);
int send_registration(int, uint32_t);
int is_part(const char*);
void clean_directory(const char*);
int parse_storage_id(const char*, uint32_t*);
int validate_registration(const char*);
int accept_connection(int, struct sockaddr_in*, socklen_t*);
uint32_t validate_client(int, char*);

#endif