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
    int clt_fd, strg_fd;
    struct sockaddr_in coord_addr, strg_addr;

    clt_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (clt_fd == -1) {
        perror("Socket");
        return EXIT_FAILURE;
    }

    //struttura del coordinatore
    memset(&coord_addr, 0, sizeof(coord_addr));
    coord_addr.sin_family = AF_INET;
    coord_addr.sin_port = htons(coord_port);
    if (inet_pton(AF_INET, ADDR, &coord_addr.sin_addr)) {
        perror("coordinator inet_pton");
        return EXIT_FAILURE;
    }

    //struttra dello storage
    memset(&strg_addr, 0, sizeof(strg_addr));
    strg_addr.sin_family = AF_INET;
    //la connessione allo storage avviene in seguito, il coordinatore fornirà i dati
    if (inet_pton(AF_INET, ADDR, &strg_addr.sin_addr)) {
        perror("storage inet_pton");
        return EXIT_FAILURE;
    }

    //inizio la connessione al coordinator
    if (connect(clt_fd, (struct sockaddr*) &coord_addr, sizeof(coord_addr)) == -1) {
        perror("Connessione al coordinatore non riuscita");
        close(clt_fd);
        return EXIT_FAILURE;
    }

    while (1) {
        //connessione riuscita al coordinator

        //agisco in base al comando inserito in esecuzione
    }

    close(clt_fd);

    return 0;
}