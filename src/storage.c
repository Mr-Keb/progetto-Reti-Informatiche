#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include "const.h"
#include "protocol.h"

/*
voglio che venga usato in questo modo
./storage <coordinator_port> <storage_port> <storage_directory>
*/

int directory_validator(const char* storage_dir) {
    struct stat st;
    if (stat(storage_dir, &st) == -1) {
        perror("Stat");
        exit(EXIT_FAILURE);
    }

    if (!S_ISDIR(st.st_mode)) {
        fprintf(stderr, "Errore: %s non è una directory.\n", storage_dir);
        exit(EXIT_FAILURE);
    }

    if (access(storage_dir, R_OK | W_OK | X_OK) == -1) {
        perror("Permessi della directory insufficienti");
        exit(EXIT_FAILURE);
    }
} 

int main(int argc, char** argv) {
    if (argc != 4) {
        fprintf(stderr, "Troppi o pochi argomenti; uso corretto:\n");
        fprintf(stderr, "%s <coordinator_port> <storage_port> <storage_directory>\n", argv[0]);
        return EXIT_FAILURE;
    }

    int coord_port = atoi(argv[1]);
    int stg_port = atoi(argv[2]);

    //controllo che il path sia utilizzabile
    directory_validator(argv[3]);

    //lo storage fa da client nella connessione con il coordinator e fa da server nelle connessioni con i client
    int coord_fd, stg_fd;
    struct sockaddr_in coord_addr, stg_addr, clt_addr;
    ssize_t clt_len;

    stg_fd = socket(AF_INET, SOCK_STREAM, 0);
    coord_fd = socket(AF_INET, SOCK_STREAM, 0);

    return 0;
}