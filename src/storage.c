#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <signal.h>
#include "const.h"
#include "protocol.h"
#include "protocol_storage.h"

/*
voglio che venga usato in questo modo
./storage <coordinator_port> <storage_port> <storage_directory>
*/

int main(int argc, char** argv) {
    if (argc != 4) {
        fprintf(stderr, "Troppi o pochi argomenti; uso corretto:\n");
        fprintf(stderr, "%s <coordinator_port> <storage_port> <storage_directory>\n", argv[0]);
        return EXIT_FAILURE;
    }

    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal SIGPIPE");
        return EXIT_FAILURE;
    }

    //controllo che il path sia utilizzabile
    if (directory_validator(argv[3]) == -1) return EXIT_FAILURE;
    
    //lo storage fa da client nella connessione con il coordinator e fa da server nelle connessioni con i client
    int stg_lstn_fd, stg_crd_fd;
    struct sockaddr_in coord_addr, stg_addr;
    uint32_t coord_port; 
    uint32_t stg_port;
    if (parse_uint(argv[1], MAX_PORT_NUM, &coord_port) != 0) return EXIT_FAILURE;
    if (parse_uint(argv[2], MAX_PORT_NUM, &stg_port) != 0) return EXIT_FAILURE;

    //buffer per la comunicazione con il coordinator
    char crd_buffer[MAX_LINE_LEN];
    //buffer per la comunicazione con i client
    char clt_buffer[MAX_LINE_LEN];

    //socket di ascolto
    stg_lstn_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (stg_lstn_fd == -1) {
        perror("listening socket");
        return EXIT_FAILURE;
    }

    //uso SO_REUSEADDR per poter riavviare i processi in caso di errore
    int opt = 1;
    setsockopt(stg_lstn_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    //inizializzazione dei descrittori dello storage
    memset(&stg_addr, 0, sizeof(stg_addr));
    stg_addr.sin_family = AF_INET;
    stg_addr.sin_port = htons(stg_port);
    stg_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(stg_lstn_fd, (struct sockaddr*) &stg_addr, sizeof(stg_addr)) == -1) {
        perror("bind");
        return EXIT_FAILURE;
    }

    if (listen(stg_lstn_fd, MAXCONN) == -1) {
        perror("listen");
        return EXIT_FAILURE;
    }

    //inizializzazione dei descrittori del coordinator
    memset(&coord_addr, 0, sizeof(coord_addr));
    coord_addr.sin_family = AF_INET;
    coord_addr.sin_port = htons(coord_port);
    if (inet_pton(AF_INET, ADDR, &coord_addr.sin_addr) <= 0) {
        perror("coordinator inet_pton");
        return EXIT_FAILURE;
    }

    //connessione al coordinatore
    stg_crd_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (stg_crd_fd == -1) {
        perror("coord socket");
        return EXIT_FAILURE;
    }

    //inizio la connessione con il coordinator
    if (connect(stg_crd_fd, (struct sockaddr*) &coord_addr, sizeof(coord_addr)) == -1) {
        perror("Errore nella connessione al coordinatore");
        close(stg_crd_fd);
        close(stg_lstn_fd);
        return EXIT_FAILURE;
    }
    printf("Connessione al coordinator riuscita!\n");

    des_conn c_crd;
    des_conn_init(&c_crd, stg_crd_fd);

    //invio del messaggio di registrazione al coordinatore
    if (send_cmd(&c_crd, "REGISTER %u\n", stg_port) == -1) {
        close(stg_crd_fd);
        return EXIT_FAILURE;
    }
    printf("Register inviato correttamente!\n");

    //connessione al coordinator riuscita, posso iniziare ad accettare i client inviati dal coordinator
    //mentre monitoro la connessione con il coordinator in caso divesse chiudersi prematuramente
    fd_set read_fds;
    fd_set master_fds;

    FD_ZERO(&master_fds);
    FD_SET(stg_lstn_fd, &master_fds);
    FD_SET(stg_crd_fd, &master_fds);

    int max_fd = (stg_lstn_fd > stg_crd_fd) ? stg_lstn_fd : stg_crd_fd;
    
    while (1) {
        read_fds = master_fds;
        int ready = select(max_fd + 1, &read_fds, NULL, NULL, NULL);

        if (ready == -1) {
            if (errno == EINTR) continue;
            perror("select");
            break;
        }
        //eseguo le operazioni di monitoraggio sulla connessione con il coordinatore
        if (FD_ISSET(stg_crd_fd, &read_fds)) {
            //attendo l'invio di qualcosa dal coordinator, la prima volta sarà REGISTERED
            int ret = recv_line(&c_crd, crd_buffer, sizeof(crd_buffer) - 1);
            if (ret == -1) {
                perror("Errore nella recv crd");
                return EXIT_FAILURE;
            }
            char* tokens[MAX_ARGS];
            char copy[sizeof(crd_buffer)];
            strcpy(copy, crd_buffer);
            if (split_message(copy, tokens) == -1) continue;
            switch (get_command_type(tokens[0])) {
            case CMD_REGISTERED:
                if (validate_registration(crd_buffer) != 0) {
                    fprintf(stderr, "Errore nella registrazione al coordinatore: %s", crd_buffer);
                    close(stg_crd_fd);
                    return EXIT_FAILURE;
                }
                printf("Registrazione al coordinator avvenuta con successo: %s", crd_buffer);
                break;
            
            case CMD_ACK:
                if (strcmp("ACK\n", crd_buffer) != 0) {
                    fprintf(stderr, "errore nella ricezione dell'ACK\n");
                    close(stg_crd_fd);
                    return EXIT_FAILURE;
                }
                break;

            default:
                fprintf(stderr, "ricevuto messaggio sconosciuto dal coordinatore: %s", crd_buffer);
                close(stg_crd_fd);
                return EXIT_FAILURE;
            }
            
        }
        //svolgo operazioni di gestione e accettazione dei client
        if (FD_ISSET(stg_lstn_fd, &read_fds)) {
            //dichiaro le variabili che userò per la connessione
            int new_fd, ret;
            char* tokens[MAX_ARGS];
            struct sockaddr_in new_addr;
            socklen_t new_len = sizeof(new_addr);
            des_conn c_clt;

            //accettazione dei client
            new_fd = accept(stg_lstn_fd, (struct sockaddr*) &new_addr, &new_len);
            if (new_fd == -1) {
                perror("accept");
                continue;
            }
            des_conn_init(&c_clt, new_fd);
            printf("Connessione al client accettata\n");
            
            //ricevo il primo messaggio del client
            ret = recv_line(&c_clt, clt_buffer, sizeof(clt_buffer));
            if (ret == -1) {
                perror("recv");
                close(new_fd);
                continue;
            }
            printf("ricevuto: %s", clt_buffer);

            //frammento il messaggio e valido
            ret = split_message(clt_buffer, tokens);
            if (ret <= 0) {
                fprintf(stderr, "Errore nel parsing del messaggio\n");
                close(new_fd);
                continue;
            }

            //valido il messaggio da parte del client
            uint32_t err = validate_client(ret, tokens);
            if (err != OK) {
                char* err_mess = err_to_str(err);
                strcpy(c_clt.snd_buffer, err_mess);
                c_clt.snd_len = strlen(c_clt.snd_buffer);
                c_clt.snd_off = 0;
                ret = send_all(&c_clt);
                if (ret == -1) perror("send");
                close(new_fd);
                continue;
            }

            //eseguo cose diverse in base al comando ricevuto
            switch (get_command_type(tokens[0])) {
            case CMD_UPLOAD:
                //UPLOAD <remote_name> <size>
                //invio READY, ho validato prima
                int r = send_cmd(&c_clt, "READY\n");
                if (r == -1) {
                    close(new_fd);
                    continue;
                }
                printf("comando READY inviato con successo\n");

                //creo il path di destinazione
                char path[512];
                snprintf(path, sizeof(path), "%s/%s.part", argv[3], tokens[1]);
                //ricevo il file
                uint32_t file_size;
                //condizione già controllata prima, faccio solo parsing
                parse_uint(tokens[2], MAX_FILE_SIZE, &file_size);
                uint32_t f = recv_file(&c_clt, path, tokens[1], file_size);
                if (f != OK) {
                    send_cmd(&c_clt, "%s", err_to_str(f));
                    remove(path);
                    close(c_clt.fd);
                    continue;
                }

                //dico al coordinatore che ho conservato il file
                if (send_cmd(&c_crd, "STORED %s %s\n", tokens[1], tokens[2]) == -1) {
                    close(c_crd.fd);
                    return EXIT_FAILURE;
                }

                //attendo l'ACK
                ret = recv_line(&c_crd, crd_buffer, sizeof(crd_buffer));
                if (ret == -1) {
                    perror("recv");
                    close(new_fd);
                    continue;
                }

                if (strcmp("ACK\n", crd_buffer) != 0) {
                    printf("ricevuto messaggio di errore %s", crd_buffer);
                    close(c_crd.fd);
                    return EXIT_FAILURE;
                }
                printf("ricevuto %s", crd_buffer);
                
                if (send_cmd(&c_clt, "STORED %s %s\n", tokens[1], tokens[2]) == -1) {
                    perror("send STORED to client");
                    close(new_fd);
                    continue;
                }

                //inserisco il file in memoria
                files[n_files].active = 1;
                parse_uint(tokens[2], MAX_FILE_SIZE, &file_size);
                files[n_files].file_size = file_size;
                strcpy(files[n_files].remote_name, tokens[1]);
                n_files++;
                break;
            
            case CMD_DOWNLOAD:
                //DOWNLOAD <remote_name>, trovo il file e ne estraggo le statistiche
                snprintf(path, sizeof(path), "%s/%s", argv[3], tokens[1]);
                size_t file_sz = 0;
                uint32_t err = find_file_size(path, &file_sz);
                if (err != OK) {
                    fprintf(stderr, "errore sul file\n");
                    send_cmd(&c_clt, "%s", err_to_str(err));
                    close(new_fd);
                    continue;
                }

                //se tutto ok invio il comando DATA <size>
                if (send_cmd(&c_clt, "DATA %zu\n", file_sz) == -1) {
                    perror("DATA al client");
                    close(new_fd);
                    continue;
                }
                //invio il file
                uint32_t s = send_file(&c_clt, path, file_sz);
                if (s != OK) {
                    fprintf(stderr, "errore nell'invio del file %s", err_to_str(s));
                    close(new_fd);
                    continue;
                }
                printf("File inviato per intero\n");
                break;
            default:
                break;
            }
        }
    }

    close(stg_lstn_fd);
    close(stg_crd_fd);
    return EXIT_FAILURE;
}