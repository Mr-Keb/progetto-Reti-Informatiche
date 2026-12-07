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

    uint32_t port = atoi(argv[1]);
    int coord_fd, new_fd;
    struct sockaddr_in coord_addr, new_addr;
    socklen_t new_fd_len;
    new_fd_len = sizeof(new_addr);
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
        new_fd = accept(coord_fd, (struct sockaddr*) &new_addr, &new_fd_len);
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
        buffer[ret] = '\0';

        switch (get_command_type(buffer)) {
        case CMD_REGISTER:
            printf("Register ricevuta: %s\n", buffer);
            uint32_t reg = accept_registration(buffer);
            if (reg != OK) {
                const char* err_msg = err_to_str(reg);
                send(new_fd, err_msg, strlen(err_msg) - 1, 0);
                fprintf(stderr, "Errore nella richiesta di registrazione\n");
                close(new_fd);
            } else {
                if (stg_in_mem >= MAX_STORAGE) {
                    fprintf(stderr, "Numero massimo di storage registrato\n");
                    close(new_fd);
                } else if (send_registered(new_fd) == -1) {
                    next_stg_id--;
                    fprintf(stderr, "Errore nella send della registered\n");
                    close(new_fd);
                } else {
                    stgs[stg_in_mem].fd = new_fd;
                    stgs[stg_in_mem].active = 1;
                    stgs[stg_in_mem].id = next_stg_id;
                    stgs[stg_in_mem].port = port;
                    stg_in_mem++;
                    printf("Registrazione andata a buon fine\n");
                }
            }
            break;
        
        case CMD_STORED:
            //interazione per lo storing dei file
            break;

        case CMD_GET:
            //indirizzamento allo storage corretto
            break;

        case CMD_PUT:
            //indirizzamento al primo storage libero
            break;

        case CMD_LIST:
            uint32_t err = validate_client(3, buffer);
            if (err != OK) {
                const char* err_msg = err_to_str(err);
                ret = send(new_fd, err_msg, strlen(err_msg), 0);
            }
            //stampa degli storage presenti con relativi file
            printf("Richiesta di LIST da un client ricevuta\n");
            //viene automaticamente validato quando faccio l'estrazione del comando
            if (send_list(new_fd) == -1) {
                fprintf(stderr, "Errore nell'invio della lista\n");
                close(new_fd);
            }
            printf("Lista inviata con successo\n");
            close(new_fd);
            break;

        case CMD_INVALID:
            const char* err_msg = "ERR BAD_REQUEST";
            send(new_fd, err_msg, strlen(err_msg), 0);
            fprintf(stderr, "Comando non valido\n");
            close(new_fd);
            break;
        
        default:
            break;
        }


    }

    return 0;
}