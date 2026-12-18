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
#include <signal.h>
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

    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal SIGPIPE");
        return EXIT_FAILURE;
    }

    uint32_t port;
    if (parse_uint(argv[1], MAX_PORT_NUM, &port) != 0) return EXIT_FAILURE;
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
                        printf("Register ricevuta: %s", buffer);
                        uint32_t reg = accept_registration(buffer, &new_port);
                        if (reg != OK) {
                            char* err_msg = err_to_str(reg);
                            
                            //inserisco il messaggio di errore nel buffer della connessione
                            int ret = prepare_cmd(c, "%s", err_msg);
                            if (ret == SEND_ERROR) {
                                close_connection(c);
                                FD_CLR(i, &master_read);
                                continue;
                            }
                            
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
                            int ret = prepare_cmd(c, "REGISTERED %u\n", (next_stg_id + 1));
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
                        printf("ricevuto messaggio %s", buffer);
                        if (num != 3) {
                            int ret = prepare_cmd(c, "ERR BAD_REQUEST\n");
                            if (ret == SEND_ERROR) {
                                close_connection(c);
                                FD_CLR(i, &master_read);
                                continue;
                            }
                            FD_CLR(i, &master_read);
                            continue;
                        }

                        uint32_t err = validate_stored(tokens);
                        if (err != OK) {
                            fprintf(stderr, "errore nella ricezione di STORED\n");
                            int ret = prepare_cmd(c, "%s", err_to_str(err));
                            if (ret == SEND_ERROR) {
                                close_connection(c);
                                FD_CLR(i, &master_read);
                                continue;
                            }
                            FD_CLR(i, &master_read);
                            continue;
                        }
                        uint32_t size;
                        //controlli già fatti da storage, faccio solo parsing
                        parse_uint(tokens[2], MAX_FILE_SIZE, &size);
                        if (inserisci_in_memoria(c, tokens[1], size) == -1) {
                            close_connection(c);
                            FD_CLR(i, &master_read);
                            continue;
                        }
                        prepare_cmd(c, "ACK\n");
                        FD_CLR(i, &master_read);
                        FD_SET(i, &master_write);
                        break;
                    
                    case CMD_GET:
                        //indirizzamento allo storage corretto
                        err = validate_client(num, tokens);
                        if (err != OK) {
                            const char* err_msg = err_to_str(err);

                            //formulo messaggio di errore
                            prepare_cmd(c, "%s", err_msg);
                            fprintf(stderr, "Errore nella richiesta di get\n");
                            FD_CLR(i, &master_read);
                            FD_SET(i, &master_write);
                            continue;
                        }

                        //cerco il file e lo storage associato
                        int storage_id = 0, storage_port = 0, file_size = 0, found = 0;
                        for (size_t i = 0; i < MAX_FILE; i++) {
                            if (files[i].active && strcmp(files[i].remote_name, tokens[1]) == 0) {
                                file_size = files[i].file_size;
                                found = 1;

                                //file trovato, trovo lo storage associato
                                for (size_t j = 0; j < MAX_STORAGE; j++) {
                                    if (stgs[j].active && stgs[j].id == files[i].stg_id) {
                                        storage_id = stgs[j].id;
                                        storage_port = stgs[j].port;
                                        break;
                                    }
                                }
                                
                            }
                        }
                        //controllo di aver trovato tutto
                        if (storage_id == 0 || found == 0) {
                            fprintf(stderr, "file o storage non trovati\n");
                            int ret = prepare_cmd(c, "ERR NOT_FOUND\n");
                            if (ret == SEND_ERROR) {
                                close_connection(c);
                                FD_CLR(i, &master_read);
                                continue;
                            }
                            FD_CLR(i, &master_read);
                            FD_SET(i, &master_write);
                            continue;
                        }
                        printf("ricevuto comando: %s", buffer);

                        //invio il comando FOUND
                        int ret = prepare_cmd(c, "FOUND %d 127.0.0.1 %d %d\n", storage_id, storage_port, file_size);
                        if (ret == SEND_ERROR) {
                            close_connection(c);
                            FD_CLR(i, &master_read);
                            continue;
                        }
                        printf("inviato comando: FOUND\n");
                        FD_CLR(i, &master_read);
                        FD_SET(i, &master_write);
                        break;
                    
                    case CMD_PUT:
                        err = validate_client(num, tokens);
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
                        printf("ricevuto comando: %s", buffer);
                        //indirizzamento allo storage con id minore
                        uint32_t stg_id = 0, stg_port = 0;
                        for (int j = 0; j < MAX_STORAGE; j++) {
                            if (!stgs[j].active) continue;

                            if (stg_id == 0 || stgs[j].id < stg_id) {
                                stg_id = stgs[j].id;
                                stg_port = stgs[j].port;
                            }
                        }

                        if (stg_id == 0 && stg_port == 0) {
                            char* err = "ERR NO_STORAGE\n";

                            //formulo messaggio di errore
                            strcpy(c->snd_buffer, err);
                            c->snd_off = 0;
                            c->snd_len = strlen(c->snd_buffer);

                            fprintf(stderr, "Errore nella richiesta di put, nessuno storage trovato\n");
                            FD_CLR(i, &master_read);
                            FD_SET(i, &master_write);
                            continue;
                        }

                        //preparo la risposta alla put
                        ret = prepare_cmd(c, "STORE %u 127.0.0.1 %u\n", stg_id, stg_port);
                        if (ret == SEND_ERROR) {
                            close_connection(c);
                            FD_CLR(i, &master_read);
                            continue;
                        }
                        FD_CLR(i, &master_read);
                        FD_SET(i, &master_write);
                        break;
                    
                    case CMD_LIST:
                        err = validate_client(num, tokens);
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
                        printf("ricevuto comando: %s", buffer);

                        //preparo le variabili per la costruzione della lista
                        c->list_next = 0;
                        c->list_active = 1;
                        //viene automaticamente validato quando faccio l'estrazione del comando
                        ret = prepare_list(c, MAX_LINE_LEN);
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

                    if (c->list_active) {
                        //sto inviando una lista, se non è ultimo blocco continuo a preparare la lista
                        if (!c->last_list_chunk) {
                            int ret = prepare_list(c, sizeof(c->snd_buffer));
                            if (ret == SEND_ERROR) {
                                close_connection(c);
                                FD_CLR(i, &master_read);
                                continue;
                            }
                        
                            FD_SET(i, &master_write);
                            continue;
                        }

                        //ho inviato anche END, posso smettere di inviare la lista
                        c->list_active = 0;
                        c->last_list_chunk = 0;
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
                        }
                        FD_SET(i, &master_read);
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