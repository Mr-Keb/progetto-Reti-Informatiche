#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include "const.h"
#include "protocol.h"
#include "protocol_coordinator.h"

/*
Voglio che venga usato come
./coordinator <coordinator_port>
*/

int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "Troppi o pochi argomenti; uso corretto:\n");
        fprintf(stderr, "%s <coordinator_port>\n", argv[0]);
        return EXIT_FAILURE;
    }

    uint16_t port = atoi(argv[1]);
    int coord_fd, clt_fd, stg_fd;
    struct sockaddr_in coord_addr, clt_addr, stg_addr;
    socklen_t clt_len, stg_len;
    char buffer[MAX_CHUNK_LEN];

    coord_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (coord_fd == -1) {
        perror("Errore nella creazione del socket coordinatore");
        return EXIT_FAILURE;
    }

    memset(&coord_addr, 0, sizeof(coord_addr));
    coord_addr.sin_family = AF_INET;
    coord_addr.sin_port = htons(port);
    coord_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(coord_fd, (struct sockaddr*) &coord_addr, sizeof(coord_addr)) == -1) {
        perror("Errore nella bind del socket coordinator");
        return EXIT_FAILURE;
    }

    if (listen(coord_fd, BACKLOG) == -1) {
        perror("Errore nella listen del coordinatore");
        return EXIT_FAILURE;
    }

    while (1) {
        clt_len = sizeof(clt_addr);
        clt_fd = accept(coord_fd, (struct sockaddr*) &clt_addr, &clt_len);
        if (clt_fd == -1) {
            perror("Errore nella accept del client");
            close(clt_fd);
            break;
        }

        int ret = recv(clt_fd, buffer, sizeof(buffer), 0);
        if (ret != 0) {
            buffer[ret] = '\0';
            if (strcmp(buffer, "ERR BAD_REQUEST") == 0) printf("%s\n", buffer);
        }
    }

    return 0;
}