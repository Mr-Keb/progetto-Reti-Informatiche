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
    uint32_t new_port = 0;
    int coord_fd, new_fd = 0;
    struct sockaddr_in coord_addr, new_addr;
    socklen_t new_fd_len;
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
    fd_set master_read;
    fd_set read_fds;
    fd_set master_write;
    fd_set write_fds;
    //clear delle liste
    FD_ZERO(&master_read);
    FD_ZERO(&read_fds);
    FD_ZERO(&master_write);
    FD_ZERO(&write_fds);

    FD_SET(coord_fd, &master_read);
    int max_fd = coord_fd;

    while (1) {
        read_fds = master_read;
        write_fds = master_write;
        int ready = select(max_fd + 1, &read_fds, &write_fds, NULL, NULL);

        if (ready == -1) {
            if (errno == EINTR) continue;
            perror("select");
            break;
        }
        
        for (int i = 0; i <= max_fd; i++) {
            if (FD_ISSET(i, &read_fds)) {
                if (i == coord_fd) {
                    //accetto tutte le connessioni in arrivo
                    while (1) {
                        new_fd_len = sizeof(new_addr);
                        //gestire il caso in cui la connect arriva troncata
                        new_fd = accept_connection(i, (struct sockaddr*) &new_addr, &new_fd_len);
                        //ricevuto EAGAIN o EWOULDBLOCK o errori nel fd, posso uscire dal ciclo
                        if (new_fd < 0) break;
                        
                        //registro il nuovo file descriptor all'interno del set
                        FD_SET(new_fd, &master_read);
                        des_conn_init(&connections[new_fd], new_fd);
                        
                        if (new_fd > max_fd) max_fd = new_fd;   //cambio il massimo in caso
                    }
                } else {
                    des_conn* c = &connections[i];
                    if (has_mess(c, buffer, sizeof(buffer)) != RECV_COMPLETE) {
                        int ret = recv_nonblock(c, buffer, MAX_LINE_LEN);
                        if (ret == RECV_INCOMPLETE) continue;
                        else if (ret == RECV_CLOSED || ret == RECV_ERROR) {
                            close_connection(c);
                            FD_CLR(i, &master_read);
                            continue;
                        }
                    }

                    char* tokens[MAX_ARGS];
                    char copy[MAX_LINE_LEN];
                    strcpy(copy, buffer);
                    int num = split_message(copy, tokens);
                    if (num <= 0) {
                        fprintf(stderr, "Errore di tokenizzazione\n");
                        continue;
                    }

                    //eseguo azioni in base al comando ricevuto
                    switch (get_command_type(tokens[0])) {
                    case CMD_REGISTER:
                        printf("Register ricevuta: %s\n", buffer);
                        uint32_t reg = accept_registration(buffer, &new_port);
                        if (reg != OK) {
                            char* err_msg = err_to_str(reg);
                            
                            //inserisco il messaggio di errore nel buffer della connessione
                            strcpy(c->snd_buffer, err_msg);
                            c->snd_off = 0;
                            c->snd_len = strlen(c->snd_buffer);
                            
                            fprintf(stderr, "Errore nella richiesta di registrazione\n");
                            FD_CLR(i, &master_read);
                            FD_SET(i, &master_write);
                            continue;
                        } else {
                            // devo spostare nel set di scrittura
                            if (stg_in_mem >= MAX_STORAGE) {
                                fprintf(stderr, "Numero massimo di storage registrato\n");
                                close_connection(c);
                                FD_CLR(i, &master_read);
                                continue;
                            }
                            c->is_storage = 1;
                            c->pending_port = new_port;
                            int ret = prepare_registered(c,next_stg_id + 1);
                            if (ret == SEND_ERROR) {
                                close_connection(c);
                                FD_CLR(i, &master_read);
                                continue;
                            }
                            FD_CLR(i, &master_read);
                            FD_SET(i, &master_write);
                        }
                        break;
                    
                    case CMD_STORED:
                        //interazione per lo storing dei file
                        break;
                    
                    case CMD_GET:
                        //indirizzamento allo storage corretto
                        uint32_t err = validate_client(num, buffer);
                        if (err != OK) {
                            const char* err_msg = err_to_str(err);

                            //formulo messaggio di errore
                            strcpy(c->snd_buffer, err_msg);
                            c->snd_off = 0;
                            c->snd_len = strlen(c->snd_buffer);

                            fprintf(stderr, "Errore nella richiesta di get\n");
                            FD_CLR(i, &master_read);
                            FD_SET(i, &master_write);
                            continue;
                        }
                        break;
                    
                    case CMD_PUT:
                        err = validate_client(num, buffer);
                        if (err != OK) {
                            const char* err_msg = err_to_str(err);

                            //formulo messaggio di errore
                            strcpy(c->snd_buffer, err_msg);
                            c->snd_off = 0;
                            c->snd_len = strlen(c->snd_buffer);

                            fprintf(stderr, "Errore nella richiesta di put\n");
                            FD_CLR(i, &master_read);
                            FD_SET(i, &master_write);
                            continue;
                        }
                        //indirizzamento allo storage con id minore
                        printf("ricevuto comando: %s", buffer);
                        break;
                    
                    case CMD_LIST:
                        err = validate_client(num, buffer);
                        if (err != OK) {
                            const char* err_msg = err_to_str(err);

                            //formulo messaggio di errore
                            strcpy(c->snd_buffer, err_msg);
                            c->snd_off = 0;
                            c->snd_len = strlen(c->snd_buffer);

                            fprintf(stderr, "Errore nella richiesta di list\n");
                            FD_CLR(i, &master_read);
                            FD_SET(i, &master_write);
                            continue;
                        }
                        //stampa degli storage presenti con relativi file
                        printf("Richiesta di LIST da un client ricevuta\n");
                        //viene automaticamente validato quando faccio l'estrazione del comando
                        int ret = prepare_list(c, MAX_LINE_LEN);
                        if (ret == SEND_ERROR) {
                            //chiusura del socket o errore di formattazione
                            close_connection(c);
                            FD_CLR(i, &master_read);
                            continue;
                        }
                        FD_CLR(i, &master_read);
                        FD_SET(i, &master_write);
                        break;

                    
                    case CMD_INVALID:
                        fprintf(stderr, "comando non valido\n");
                        const char* err_msg = "ERR BAD_REQUEST\n";
                        strcpy(c->snd_buffer, err_msg);
                        c->snd_len = strlen(c->snd_buffer);
                        c->snd_off = 0;
                        FD_CLR(i, &master_read);
                        FD_SET(i, &master_write);
                        break;

                    default:
                        break;
                    }
                }

            }

            if (FD_ISSET(i, &write_fds)) {
                des_conn* c = &connections[i];
                char copy[MAX_LINE_LEN];
                stpcpy(copy, c->snd_buffer);

                //controllo se c'è già qualcosa da mandare su questa connessione e in caso invio
                int ret = handle_send(c);
                if (ret == SEND_ERROR || ret == SEND_CLOSED) {
                    fprintf(stderr, "Errore o socket chiuso prematuramente (send)\n");
                    FD_CLR(i, &master_read);
                    FD_CLR(i, &master_write);
                    close_connection(c);
                    continue;
                } else if (ret == SEND_INCOMPLETE) continue;
                else {
                    FD_CLR(i, &master_write);
                    //se ho errore chiudo tutto
                    if (strncmp(copy, "ERR", 3) == 0) {
                        close_connection(c);
                        FD_CLR(i, &master_read);
                        continue;
                    }
                    // quando devo registrare uno storage faccio
                    if (c->is_storage) {
                        if (!c->in_mem) {
                            for (int j = 0; j < MAX_STORAGE; j++) {
                                if (stgs[j].active) continue;

                                //assegno al primo slot non attivo
                                stgs[j].active = 1;
                                stgs[j].fd = i;
                                stgs[j].id = ++next_stg_id;
                                stgs[j].port = c->pending_port;
                                stgs[j].indexes = 0;
                                stg_in_mem++;

                                //notifico inserimento in memoria
                                c->in_mem = 1;
                                break;
                            }
                            printf("Registrazione andata a buon fine\n");
                            FD_SET(i, &master_read);
                        }
                    } else {
                        close_connection(c);
                    }
                    continue;
                }
            }
        }
    }

    return 0;
}