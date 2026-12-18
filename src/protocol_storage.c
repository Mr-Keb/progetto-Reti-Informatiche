#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include "const.h"
#include "protocol.h"
#include "protocol_storage.h"

int n_files = 0;
file_des files[MAX_FILE];

int directory_validator(const char* storage_dir) {
    struct stat st;
    if (stat(storage_dir, &st) == -1) {
        perror("Stat");
        return -1;
    }

    if (!S_ISDIR(st.st_mode)) {
        fprintf(stderr, "Errore: %s non è una directory.\n", storage_dir);
        return -1;
    }

    if (access(storage_dir, R_OK | W_OK | X_OK) == -1) {
        perror("Permessi della directory insufficienti");
        return -1;
    }

    return 0;
} 

int is_part(const char* name) {
    size_t len = strlen(name);
    const char* suff = ".part";
    size_t suff_len = 5;

    if (len <= suff_len) {
        return 0;
    }

    return strcmp(name + (len - suff_len), suff) == 0;
}

int parse_storage_id(const char* buf, uint32_t* stg_id) {
    if (sscanf(buf, "%u", stg_id) != 1) return -1;

    return 0;
}

int validate_registration(const char* buf) {
    uint32_t stg_id;

    //estraggo i vari campi dal buffer, uso 11 come lunghezza della stringa "REGISTERED "
    if (strncmp(buf, "REGISTERED ", 11) != 0 || parse_storage_id(buf + 11, &stg_id) != 0) return -1;

    return 0;
}

uint32_t validate_client(int n_arg, char** args) {
    //UPLOAD <remote_name> <size>
    //DOWNLOAD <remote_name>
    //devo controllare se il remote_name è sia presente nello storage
    if (strcmp(args[0], "UPLOAD") == 0 && n_arg == 3) {
        if (n_files >= MAX_FILE) return ERR_IO;
        uint32_t file_size;
        uint32_t err = control_remote_name(args[1]);
        if (err != OK) return err;
        if (parse_uint(args[2], MAX_FILE_SIZE, &file_size)) return ERR_INVALID_SIZE;
        for (int i = 0; i < MAX_FILE; i++) {
            if (files[i].active && strcmp(files[i].remote_name, args[1]) == 0) return ERR_FILE_EXISTS;
        }
        return OK;
    } else if (strcmp(args[0], "DOWNLOAD") == 0 && n_arg == 2) {
        uint32_t err = control_remote_name(args[1]);
        if (err != OK) return err;
        //controllo l'esistenza del file
        for (int i = 0; i < MAX_FILE; i++) {
            if (files[i].active && strcmp(files[i].remote_name, args[1]) == 0) return OK;
        }
        return ERR_NOT_FOUND;
    } 
    
    return ERR_BAD_REQUEST;
}

uint32_t find_file_size(const char* file_name, size_t* size) {
    struct stat st;

    if (stat(file_name, &st) == -1 || !S_ISREG(st.st_mode)) return ERR_NOT_FOUND;
    *size = st.st_size;
    return OK;
}