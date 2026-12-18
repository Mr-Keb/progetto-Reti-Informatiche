#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include "const.h"
#include "protocol.h"
#include "protocol_client.h"

uint32_t validate_client(int n_arg, char** args) {
    if (!args) return ERR_BAD_REQUEST;

    if (n_arg != 3 && n_arg != 5) {
        fprintf(stderr, "Numero scorretto di argomenti per il comando: %d\n", n_arg);
        return ERR_BAD_REQUEST;
    }

    if ((strcmp(args[2], "put") || n_arg != 5) && (strcmp(args[2], "get") || n_arg != 5) && (strcmp(args[2], "list") || n_arg != 3)) {
        fprintf(stderr, "Comando non riconosciuto o numero di argomenti scorretto\n");
        return ERR_BAD_REQUEST;
    }

    return OK;
}

//ha come valore di ritorno la size del file se è ammissibile
int get_file_stats(char* path, char* name) {
    if (!path) return -1;

    uint32_t err = control_remote_name(name);
    if (err != OK) {
        fprintf(stderr, "Nome del file non valido\n");
        return -1;
    }
    //ricavo le statistiche
    struct stat st;
    if (stat(path, &st) == -1 || !S_ISREG(st.st_mode)) {
        perror("stat");
        return -1;
    }
    //controllo la grandezza
    if (st.st_size > MAX_FILE_SIZE) {
        fprintf(stderr, "File troppo grande per l'invio\n");
        return -1;
    }
    //se tutto ok restituisco la size
    return st.st_size;
}

//recupero dei campi per identificare lo storage a cui connettersi, recupera anche eventuale size
//ritorna la porta dello storage in caso di successo, altrimenti -1
int route_storage(char* mess, int found, size_t* size) {
    if (!mess) return -1;

    char* tokens[MAX_ARGS];

    int num = split_message(mess, tokens);
    if (!found) {
        //sto attendendo STORE
        if (num != 4 || strcmp("STORE", tokens[0]) != 0) return -1;
    } else {
        //atteso FOUND
        if (num != 5 || strcmp("FOUND", tokens[0]) != 0) return -1;
    }

    uint32_t stg_id, stg_port;

    //verifico l'id che sia > 0
    if (parse_uint(tokens[1], __UINT32_MAX__, &stg_id) != 0 || stg_id == 0) return -1;
    //controllo IP?

    //verifico la porta
    if (parse_uint(tokens[3], MAX_PORT_NUM, &stg_port) != 0 || stg_port == 0) return -1;

    //nel caso di FOUND verifico ed estraggo size
    uint32_t file_size;
    if (found) {
        if (parse_uint(tokens[4], MAX_FILE_SIZE, &file_size) != 0) return -1;
        if (size != NULL) *size = atoi(tokens[4]);
    }

    return (int)stg_port;
}