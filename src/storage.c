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

void directory_validator(const char* storage_dir) {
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

    uint32_t coord_port = atoi(argv[1]);
    uint32_t stg_port = atoi(argv[2]);

    //controllo che il path sia utilizzabile
    directory_validator(argv[3]);

    //lo storage fa da client nella connessione con il coordinator e fa da server nelle connessioni con i client
    int coord_fd, stg_fd;
    struct sockaddr_in coord_addr, stg_addr, clt_addr;
    ssize_t clt_len;

    //inizializzazione dei descrittori del coordinator
    memset(&coord_addr, 0, sizeof(coord_addr));
    coord_addr.sin_family = AF_INET;
    coord_addr.sin_port = htons(coord_port);
    coord_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    //inizializzazione dei descrittori dello storage
    memset(&stg_addr, 0, sizeof(stg_addr));
    stg_addr.sin_family = AF_INET;
    stg_addr.sin_port = htons(stg_port);
    stg_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    stg_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (stg_fd == -1) {
        perror("Errore nella creazione del socket");
        close(stg_fd);
        return EXIT_FAILURE;
    }

    return 0;
}