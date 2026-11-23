#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include "utility.h"

/* 
voglio che vangano utilizzati così
./client <coordinator_port> put <local_ﬁle> <remote_name>
./client <coordinator_port> get <remote_name> <local_ﬁle>
./client <coordinator_port> list
*/

void invalid_use(char* arg) {
    fprintf(stderr, "%s <coordinator_port> put <local_ﬁle> <remote_name>\n", arg);
    fprintf(stderr, "%s <coordinator_port> get <remote_name> <local_ﬁle>\n", arg);
    fprintf(stderr, "%s <coordinator_port> list\n", arg);
}

int main(int argc, char** argv) {
    if (argc != 3 && argc != 5) {
        fprintf(stderr, "Troppi o pochi argomenti inseriti:\n");
        invalid_use(argv[0]);
        return EXIT_FAILURE;
    }

    if ((strcmp(argv[2], "put") || argc != 5) && (strcmp(argv[2], "get") || argc != 5) && (strcmp(argv[2], "list") || argc != 3)) {
        fprintf(stderr, "Numero errato di argomenti per il comando\n");
        invalid_use(argv[0]);
        return EXIT_FAILURE;
    }

    int coord_port = atoi(argv[1]);
    int strg_fd, coord_fd;
    sockaddr_in coord_addr, strg_addr;

    strg_fd = socket(AF_INET, SOCK_STREAM, 0);
    coord_fd = socket(AF_INET, SOCK_STREAM, 0);
    if ((strg_fd  == -1) || (coord_fd == -1)) {
        fprintf(stderr, "Errore nella creazione dei socket\n");
        return EXIT_FAILURE;
    }

    //struttura del coordinatore
    memset(&coord_addr, 0, sizeof(coord_addr));
    coord_addr.sin_family = AF_INET;
    coord_addr.sin_port = htons(coord_port);
    inet_pton(AF_INET, ADDR, &coord_addr.sin_addr);

    if (connect(coord_fd, (sockaddr*) &coord_addr, sizeof(coord_addr)) == -1) {
        fprintf(stderr, "Connessione al coordinatore non riuscita\n");
        return EXIT_FAILURE;
    }

    //struttra dello storage
    memset(&strg_addr, 0, sizeof(strg_addr));
    strg_addr.sin_family = AF_INET;
    //la connessione allo storage sarà gestita dal coordinator
    //strg_addr.sin_port = htons(strg_port);
    inet_pton(AF_INET, ADDR, &strg_addr.sin_addr);

    
    return 0;
}