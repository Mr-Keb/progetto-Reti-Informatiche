#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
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
    int coord_fd, new_fd = 0;
    struct sockaddr_in coord_addr, new_addr;
    socklen_t new_fd_len;
    new_fd_len = sizeof(new_addr);
    char buffer[MAX_LINE_LEN];

    coord_fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
    if (coord_fd == -1) {
        perror("Errore nella creazione del socket coordinatore");
        return EXIT_FAILURE;
    }

    //uso SO_REUSEADDR per poter riavviare i processi in caso di errore
    int opt = 1;
    setsockopt(coord_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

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

    //descrittori di socket per la select
    fd_set master;
    fd_set read_fds;
    //clear delle liste
    FD_ZERO(&master);
    FD_ZERO(&read_fds);

    FD_SET(coord_fd, &master);
    int max_fd = coord_fd;

    while (1) {
        read_fds = master;
        int ready = select(max_fd + 1, &read_fds, NULL, NULL, NULL);

        if (ready == -1) {
            if (errno == EINTR) continue;
            perror("select");
            break;
        }
        
        for (int i = 0; i <= max_fd; i++) {
            if (!FD_ISSET(i, &read_fds)) continue;

            if (i == coord_fd) {
                //accetto tutte le connessioni in arrivo
                while (1) {
                    //gestire il caso in cui la connect arriva troncata
                    new_fd = accept_connection(i, new_addr, new_fd_len);
                    //ricevuto EAGAIN o EWOULDBLOCK o errori nel fd, posso uscire dal ciclo
                    if (new_fd < 0) break;

                    //registro il nuovo file descriptor all'interno del set
                    FD_SET(new_fd, &master);

                    //associo il socket ad una connessione
                    connections[new_fd].fd = new_fd;
                    connections[new_fd].active = 1;
                    connections[new_fd].rec_len = 0;
                    connections[new_fd].snd_len = 0;
                    connections[new_fd].snd_off = 0;
                    if (new_fd > max_fd) max_fd = new_fd;   //cambio il massimo in caso
                }
            } else {
                int ret = recv(i, buffer, sizeof(buffer) - 1, 0);
                if (ret == -1) {
                    perror("errore nella recv");
                    continue;
                } else if (ret == 0) {
                    fprintf(stderr, "Socket chiuso permaturamente\n");
                    continue;
                }
                buffer[ret] = '\0';
                
                //eseguo azioni in base al comando ricevuto
                switch (get_command_type(buffer)) {
                case CMD_REGISTER:
                    printf("Register ricevuta: %s\n", buffer);
                    uint32_t reg = accept_registration(buffer);
                    if (reg != OK) {
                        const char* err_msg = err_to_str(reg);
                        send(i, err_msg, strlen(err_msg) - 1, 0);
                        fprintf(stderr, "Errore nella richiesta di registrazione\n");
                        close(i);
                    } else {
                        if (stg_in_mem >= MAX_STORAGE) {
                            fprintf(stderr, "Numero massimo di storage registrato\n");
                            close(i);
                        } else if (send_registered(i) == -1) {
                            next_stg_id--;
                            fprintf(stderr, "Errore nella send della registered\n");
                            close(i);
                        } else {
                            stgs[stg_in_mem].fd = i;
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
                        ret = send(i, err_msg, strlen(err_msg), 0);
                    }
                    //stampa degli storage presenti con relativi file
                    printf("Richiesta di LIST da un client ricevuta\n");
                    //viene automaticamente validato quando faccio l'estrazione del comando
                    if (send_list(i) == -1) {
                        fprintf(stderr, "Errore nell'invio della lista\n");
                        FD_CLR(i, &master);
                        close(i);
                    }
                    printf("Lista inviata con successo\n");
                    FD_CLR(i, &master);
                    close(i);
                    break;
                
                case CMD_INVALID:
                    const char* err_msg = "ERR BAD_REQUEST";
                    send(i, err_msg, strlen(err_msg), 0);
                    fprintf(stderr, "Comando non valido\n");
                    close(i);
                    break;
                
                default:
                    break;
                }

            }

        }

    }

    return 0;
}