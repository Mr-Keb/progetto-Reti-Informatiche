#ifndef PROTOCOL_H
#define PROTOCOL_H

uint32_t validate_client(int, char**);
uint32_t control_remote_name(const char*);
uint32_t is_valid_name_char(u_char);
char* err_to_str(uint32_t);

#endif