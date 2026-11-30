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

int send_registration(int fd, uint16_t port) {
    char msg[64];
    int len = snprintf(msg, sizeof(msg), "%s %u", REGISTER, port);

    if (len < 0 || sizeof(len) >= sizeof(msg)) {
        return -1;
    }

    printf("Invio di %s\n", msg);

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