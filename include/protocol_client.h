#ifndef PROTOCOL_CLIENT_H
#define PROTOCOL_CLIENT_H

uint32_t validate_client(int, char**);
int send_cmd(des_conn*, const char*, ...) __attribute__((format(printf, 2, 3)));
int get_file_stats(char*, char*);

#endif