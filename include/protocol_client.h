#ifndef PROTOCOL_CLIENT_H
#define PROTOCOL_CLIENT_H

uint32_t validate_client(int, char**);
int send_cmd(des_conn*, char*, size_t);

#endif