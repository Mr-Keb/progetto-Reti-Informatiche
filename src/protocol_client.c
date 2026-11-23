#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include "protocol.h"
#include "protocol_client.h"

char* validate_client(int n_arg, char** args) {
    if (n_arg != 3 && n_arg != 5) {
        fprintf(stderr, "Numero errato di argomenti inseriti:\n");
        return err_to_str(ERR_BAD_REQUEST);
    }

    if ((strcmp(args[2], "put") || n_arg != 5) && (strcmp(args[2], "get") || n_arg != 5) && (strcmp(args[2], "list") || n_arg != 3)) {
        fprintf(stderr, "Numero errato di argomenti per il comando\n");
        return err_to_str(ERR_BAD_REQUEST);
    }

    return err_to_str(OK);
}