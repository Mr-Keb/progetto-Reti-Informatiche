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
#include "protocol_client.h"

/* 
voglio che vangano utilizzati così
./client <coordinator_port> put <local_file> <remote_name>
./client <coordinator_port> get <remote_name> <local_file>
./client <coordinator_port> list
*/

void invalid_use(char* arg) {
    fprintf(stderr, "%s <coordinator_port> put <local_file> <remote_name>\n", arg);
    fprintf(stderr, "%s <coordinator_port> get <remote_name> <local_file>\n", arg);
    fprintf(stderr, "%s <coordinator_port> list\n", arg);

}

int main(int argc, char** argv) {
    uint32_t err = validate_client(argc, argv);
    if (err != OK) {
        invalid_use(argv[0]);
        return EXIT_FAILURE;
    }

    uint16_t coord_port = atoi(argv[1]);
    int crd_fd, stg_fd;
    struct sockaddr_in coord_addr, strg_addr;
    char buffer[MAX_LINE_LEN];

    crd_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (crd_fd == -1) {
        perror("Socket");
        return EXIT_FAILURE;
    }

    stg_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (stg_fd == -1) {
        perror("socket storage");
        return EXIT_FAILURE;
    }

    //struttura del coordinatore
    memset(&coord_addr, 0, sizeof(coord_addr));
    coord_addr.sin_family = AF_INET;
    coord_addr.sin_port = htons(coord_port);
    if (inet_pton(AF_INET, ADDR, &coord_addr.sin_addr) <= 0) {
        perror("coordinator inet_pton");
        return EXIT_FAILURE;
    }

    //struttra dello storage
    memset(&strg_addr, 0, sizeof(strg_addr));
    strg_addr.sin_family = AF_INET;
    //la connessione allo storage avviene in seguito, il coordinatore fornirà i dati
    if (inet_pton(AF_INET, ADDR, &strg_addr.sin_addr) <= 0) {
        perror("storage inet_pton");
        return EXIT_FAILURE;
    }

    //inizio la connessione al coordinator
    if (connect(crd_fd, (struct sockaddr*) &coord_addr, sizeof(coord_addr)) == -1) {
        perror("Connessione al coordinatore non riuscita");
        close(crd_fd);
        return EXIT_FAILURE;
    }
    printf("Connessione al coordinatore avvenuta\n");

    //inizializzo la connessione tramite il descrittore
    des_conn crd_conn, stg_conn;
    des_conn_init(&crd_conn, crd_fd);

    //connessione riuscita al coordinator, agisco in base al comando inserito in esecuzione
    switch (get_command_type(argv[2]))
    {
    case CMD_GET:
        int r = send_cmd(&crd_conn, "GET %s\n", argv[3]);
        if (r == -1) {
            close(crd_fd);
            return EXIT_FAILURE;
        }

        //se il coordinator restituisce FOUND parlo con lo storage che mi ha dato
        r = recv_line(&crd_conn, buffer, sizeof(buffer));
        if (r == -1) {
            perror("ricezione dal coordinatore");
            close(crd_fd);
            return EXIT_FAILURE;
        } else if (r == 0) {
            fprintf(stderr, "Socket del coordinatore chiuso prematuramente\n");
            close(crd_fd);
            return EXIT_FAILURE;
        }
        printf("ricevute info: %s", buffer);
        close(crd_fd);

        //controllo il messaggio di FOUND
        size_t file_size = 0;
        int g = route_storage(buffer, 1, &file_size);
        if (g == -1) {
            return EXIT_FAILURE;
        }

        //se non è errore mi sposto verso lo storage
        strg_addr.sin_port = htons(g);
        if (connect(stg_fd, (struct sockaddr*) &strg_addr, sizeof(strg_addr)) == -1) {
            perror("connect allo storage");
            return EXIT_FAILURE;
        }
        printf("connessione allo storage riuscita\n");

        //invio il comando allo storage
        des_conn_init(&stg_conn, stg_fd);
        r = send_cmd(&stg_conn, "DOWNLOAD %s\n", argv[3]);
        if (r == -1) {
            close(stg_fd);
            return EXIT_FAILURE;
        }
        printf("inviato comando di get\n");

        //attendo il messaggio DATA <file_size>
        r = recv_line(&stg_conn, buffer, sizeof(buffer));
        if (r == -1) {
            perror("ricezione dal coordinatore");
            close(crd_fd);
            return EXIT_FAILURE;
        } else if (r == 0) {
            fprintf(stderr, "Socket del coordinatore chiuso prematuramente\n");
            close(crd_fd);
            return EXIT_FAILURE;
        }
        printf("ricevuto messaggio %s", buffer);

        //controllo la correttezza dei campi ricevuti
        char* tokens[MAX_ARGS];
        split_message(buffer, tokens);
        if (strcmp(tokens[0], "DATA") != 0) {
            fprintf(stderr, "comando non riconosciuto\n");
            send_cmd(&stg_conn, "ERR BAD_REQUEST\n");
            close(stg_fd);
            return EXIT_FAILURE;
        }else if (atoi(tokens[1]) != (int)file_size) {
            fprintf(stderr, "size coordinator e storage non coincidono\n");
            send_cmd(&stg_conn, "ERR INVALID_SIZE\n");
            close(stg_fd);
            return EXIT_FAILURE;
        }

        char path[512];
        snprintf(path, sizeof(path), "%s.part", argv[3]);
        err = recv_file(&stg_conn, path, argv[3], file_size);
        if (err != OK) {
            send_cmd(&stg_conn, "%s", err_to_str(err));
            remove(path);
            close(stg_fd);
            return EXIT_FAILURE;
        }
        printf("file ricevuto correttamente\n");
        close(stg_fd);
        return EXIT_SUCCESS;
    
    case CMD_PUT:
        //ricavo le statistiche del file e ne verifico le condizioni su nome e size
        int sz = get_file_stats(argv[3], argv[4]);
        if (sz == -1) {
            close(crd_fd);
            return EXIT_FAILURE;
        }

        //la size del file è buona, formo il messaggio di put per il coordinatore
        r = send_cmd(&crd_conn, "PUT %s %d\n", argv[4], sz);
        if (r == -1) {
            close(crd_fd);
            return EXIT_FAILURE;
        }
        printf("PUT inviato\n");
        //attendo risposta dal coordinatore
        r = recv_line(&crd_conn, buffer, sizeof(buffer) - 1);
        if (r == -1) {
            perror("ricezione dal coordinatore");
            close(crd_fd);
            return EXIT_FAILURE;
        } else if (r == 0) {
            fprintf(stderr, "Socket del coordinatore chiuso prematuramente\n");
            close(crd_fd);
            return EXIT_FAILURE;
        }
        printf("ricevute info: %s", buffer);

        //sposto la comunicazione verso lo storage usando i campi inviati dal coordinator
        int p = route_storage(buffer, 0, NULL);
        if (p == -1) {
            fprintf(stderr, "errore nel recuper delle info dello storage\n");
            close(crd_fd);
            return EXIT_FAILURE;    
        }
        printf("ricevuta porta %d\n", p);
        //chiudo connessione al coordinatore
        close(crd_fd);

        //mi connetto allo storage
        strg_addr.sin_port = htons(p);
        if (connect(stg_fd, (struct sockaddr*) &strg_addr, sizeof(strg_addr)) == -1) {
            perror("connect allo storage");
            return EXIT_FAILURE;
        }
        printf("connessione allo storage riuscita\n");

        //invio il comando allo storage
        des_conn_init(&stg_conn, stg_fd);
        r = send_cmd(&stg_conn, "UPLOAD %s %d\n", argv[4], sz);
        if (r == -1) {
            close(stg_fd);
            return EXIT_FAILURE;
        }
        printf("inviato comando di put\n");

        //ricevo il READY dallo storage
        r = recv_line(&stg_conn, buffer, sizeof(buffer));
        if (r == -1) {
            perror("ricezione dallo storage");
            close(stg_fd);
            return EXIT_FAILURE;
        } else if (r == 0) {
            fprintf(stderr, "Socket dello storage chiuso prematuramente\n");
            close(stg_fd);
            return EXIT_FAILURE;
        }
        printf("ricevuto comando: %s", buffer);

        if (strcmp(buffer, "READY\n") != 0) {
            fprintf(stderr, "comando ricevuto errato\n");
            close(stg_fd);
            return EXIT_FAILURE;
        }
        //invio il file allo storage
        uint32_t s = send_file(&stg_conn, argv[3], sz);
        if (s != OK) {
            fprintf(stderr, "errore nell'invio del file %s", err_to_str(s));
            close(stg_fd);
            return EXIT_FAILURE;
        }
        printf("File inviato per intero\n");

        //attendo di ricevere STORED
        r = recv_line(&stg_conn, buffer, sizeof(buffer));
        if (r == -1) {
            perror("ricezione dallo storage");
            close(stg_fd);
            return EXIT_FAILURE;
        } else if (r == 0) {
            fprintf(stderr, "Socket dello storage chiuso prematuramente\n");
            close(stg_fd);
            return EXIT_FAILURE;
        }
        printf("Ricevuto messaggio %s", buffer);
        close(stg_fd);
        return EXIT_SUCCESS;

    case CMD_LIST:
        //invio il comando al coordinatore
        int ret = send_cmd(&crd_conn, "LIST\n");
        if (ret == -1) return EXIT_FAILURE;
        
        printf("Comando list inviato\n");

        while (1) {
            //ricevo la lista DEVO USARE UNA FUNZIONE CHE RICONOSCE LA FINE DI MESSAGGIO CON \n
            ret = recv_line(&crd_conn, buffer, sizeof(buffer));
            if (ret == -1) {
                perror("ricezione dal coordinatore");
                close(crd_fd);
                return EXIT_FAILURE;
            } else if (ret == 0) {
                fprintf(stderr, "Socket del coordinatore chiuso prematuramente\n");
                close(crd_fd);
                return EXIT_FAILURE;
            }
            printf("%s", buffer);

            if (strcmp(buffer, "END\n") == 0) break;
        }

        close(crd_fd);
        return EXIT_SUCCESS;
    
    default:
        close(crd_fd);
        return EXIT_FAILURE;
    }
}