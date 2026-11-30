#ifndef PROTOCOL_STORAGE_H
#define PROTOCOL_STORAGE_H

#define MAXCONN 16
#define REGISTER "REGISTER"

int directory_validator(const char*);
int send_registration(int, uint16_t);

#endif