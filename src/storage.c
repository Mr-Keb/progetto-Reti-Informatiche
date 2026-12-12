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

    //controllo che il path sia utilizzabile
    if (directory_validator(argv[3]) == -1) return EXIT_FAILURE;
    
    //lo storage fa da client nella connessione con il coordinator e fa da server nelle connessioni con i client
    int stg_lstn_fd, stg_crd_fd;
    struct sockaddr_in coord_addr, stg_addr;
    uint32_t coord_port = atoi(argv[1]);
    uint32_t stg_port = atoi(argv[2]);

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
        return EXIT_FAILURE;
    }
    printf("Connessione al coordinator riuscita!\n");

    //invio del messaggio di registrazione al coordinatore
    if (send_registration(stg_crd_fd, stg_port) == -1) {
        return EXIT_FAILURE;
    }
    printf("Register inviato correttamente!\n");

    des_conn c_crd;
    des_conn_init(&c_crd, stg_crd_fd);

    //attendo l'invio di REGISTERED da parte del coordinator
    int ret = recv_line(&c_crd, crd_buffer, sizeof(crd_buffer) - 1);
    if (ret == -1) {
        perror("Errore nella recv di registrazione");
        return EXIT_FAILURE;
    } else if (ret == 0) {
        fprintf(stderr, "Errore nella rcv della registrazione: socket chiuso prematuramente\n");
        return EXIT_FAILURE;
    }

    //se ret non è 0 o -1 ho ricevuto un messaggio, lo controllo per vedere se tutto ok
    crd_buffer[ret] = '\0';
    if (validate_registration(crd_buffer) != 0) {
        fprintf(stderr, "Errore nella registrazione al coordinatore: %s\n", crd_buffer);
        return EXIT_FAILURE;
    }
    printf("Registrazione al coordinator avvenuta con successo: %s\n", crd_buffer);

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
            int ret = recv_line(&c_crd, clt_buffer, MAX_LINE_LEN - 1);
            if (ret == -1) {
                perror("recv");
                continue;
            } else if (ret == 0) {
                fprintf(stderr, "socket del coordinatore chiuso prematuramente\n");
                break;
            }

            //gestione di eventuali altri messaggi da e per il coordinatore
        }

        //svolgo operazioni di gestione e accettazione dei client
        if (FD_ISSET(stg_lstn_fd, &read_fds)) {
            //dichiaro le variabili che userò per la connessione
            int new_fd, ret;
            char buf[MAX_LINE_LEN];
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
            
            //ricevo il primo messaggio del client
            ret = recv_line(&c_clt, buf, sizeof(buf));
            if (ret == -1) {
                perror("recv");
                close(new_fd);
                continue;
            } else if (ret == 0) {
                fprintf(stderr, "socket del client chiuso prematuramente\n");
                continue;
            }

            //frammento il messaggio e valido
            ret = split_message(buf, tokens);
            if (ret < 0) {
                fprintf(stderr, "Errore nel parsing del messaggio\n");
                close(new_fd);
                continue;
            }

            uint32_t err = validate_client(ret, tokens[0]);
            if (err != OK) {
                const char* err_mess = err_to_str(err);
                ret = send(new_fd, err_mess, strlen(err_mess), 0);
                if (ret == -1) {
                    perror("send");
                    close(new_fd);
                    continue;
                } else if (ret == 0) {
                    fprintf(stderr, "socket client chiuso prematuramente\n");
                    continue;
                }
            }

            //eseguo cose diverse in base al comando ricevuto
            switch (get_command_type(tokens[0])) {
            case CMD_UPLOAD:
                
                break;
            
            case CMD_DOWNLOAD:
                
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