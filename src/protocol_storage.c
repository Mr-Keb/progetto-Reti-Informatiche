#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include "const.h"
#include "protocol.h"
#include "protocol_storage.h"

fd_set read_fds;        //insieme dei descrittori da manipolare, listen e coord

int directory_validator(const char* storage_dir) {
    struct stat st;
    if (stat(storage_dir, &st) == -1) {
        perror("Stat");
        return -1;
    }

    if (!S_ISDIR(st.st_mode)) {
        fprintf(stderr, "Errore: %s non è una directory.\n", storage_dir);
        return -1;
    }

    if (access(storage_dir, R_OK | W_OK | X_OK) == -1) {
        perror("Permessi della directory insufficienti");
        return -1;
    }

    return 0;
} 

int send_registration(int fd, uint32_t port) {
    char msg[MAX_CHUNK_LEN];
    int len = snprintf(msg, MAX_CHUNK_LEN, "REGISTER %u", port);

    if (len < 0 || len >= MAX_CHUNK_LEN) {
        fprintf(stderr, "Errore nella formazione della richiesta\n");
        return -1;
    }

    int ret = send(fd, msg, len, 0);
    if (ret == -1) {
        perror("Send della registrazione");
        return -1;
    } else if (ret == 0) {
        fprintf(stderr, "Socket del coordinator chiuso precocemente\n");
        return -1;
    }
    
    return 0;
}

int is_part(const char* name) {
    size_t len = strlen(name);
    const char* suff = ".part";
    size_t suff_len = 5;

    if (len <= suff_len) {
        return 0;
    }

    return strcmp(name + (len - suff_len), suff) == 0;
}

void clean_directory(const char* dir) {
    
}

int parse_storage_id(const char* buf, uint32_t* stg_id) {
    if (sscanf(buf, "%u", stg_id) != 1) {
        return -1;
    }

    return 0;
}

int validate_registration(const char* buf) {
    uint32_t stg_id;

    //estraggo i vari campi dal buffer, uso 11 come lunghezza della stringa "REGISTERED "
    if (strncmp(buf, "REGISTERED ", 11) != 0 || parse_storage_id(buf + 11, &stg_id) != 0) {
        return -1;
    }

    return 0;
}