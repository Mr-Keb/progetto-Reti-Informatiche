#ifndef PROTOCOL_CLIENT_H
#define PROTOCOL_CLIENT_H

uint32_t validate_client(int, char**);
int get_file_stats(char*, char*);
int route_storage(char*, int, size_t*);

#endif