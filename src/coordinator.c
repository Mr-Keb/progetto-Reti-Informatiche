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
    int coord_fd, clt_fd, new_fd;
    struct sockaddr_in coord_addr, clt_addr, stg_addr;
    socklen_t clt_len, stg_len;
    stg_len = sizeof(stg_addr);
    clt_len = sizeof(clt_addr);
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

    if (listen(coord_fd, MAX_STORAGE) == -1) {
        perror("Errore nella listen del coordinatore");
        return EXIT_FAILURE;
    }

    

    while (1) {
        //prova per la connessione di uno storage
        new_fd = accept(coord_fd, (struct sockaddr*) &stg_addr, &stg_len);
        if (new_fd < 0) {
            perror("accept in arrivo");
            continue;
        }

        int ret = recv(new_fd, buffer, sizeof(buffer) - 1, 0);
        if (ret == -1) {
            perror("errore nella recv");
            continue;
        } else if (ret == 0) {
            fprintf(stderr, "Socket chiuso permaturamente\n");
            continue;
        }

        switch (get_command_type(buffer))
        {
        case CMD_REGISTER:
            if (accept_registration(buffer) != -1) 
            break;
        
        default:
            break;
        }

        if (accept_registration(buffer) == -1) {
            fprintf(stderr, "Regsitrazione malformata");
            close(new_fd);
            continue;
        }
        printf("Storage registrato con successo\n");
    }

    return 0;
}