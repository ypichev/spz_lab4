#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fs.h"

int main() {
    char cmd[256];
    
    printf("Драйвер ФС запущено. Можна вводити команди (наприклад: mkfs 10, ls, create file.txt)\n");
    
    while (1) {
        printf("> ");
        if (!fgets(cmd, sizeof(cmd), stdin)) break;
        
        char *token = strtok(cmd, " \n");
        if (!token) continue;
        
        if (strcmp(token, "mkfs") == 0) {
            token = strtok(NULL, " \n");
            if (token) fs_mkfs(atoi(token));
        } else if (strcmp(token, "ls") == 0) {
            fs_ls();
        } else if (strcmp(token, "create") == 0) {
            token = strtok(NULL, " \n");
            if (token) fs_create(token);
        } else if (strcmp(token, "stat") == 0) {
            token = strtok(NULL, " \n");
            if (token) fs_stat(token);
        } else if (strcmp(token, "link") == 0) {
            char *t1 = strtok(NULL, " \n");
            char *t2 = strtok(NULL, " \n");
            if (t1 && t2) fs_link(t1, t2);
        } else if (strcmp(token, "unlink") == 0) {
            token = strtok(NULL, " \n");
            if (token) fs_unlink(token);
        } else if (strcmp(token, "open") == 0) {
            token = strtok(NULL, " \n");
            if (token) fs_open(token);
        } else if (strcmp(token, "close") == 0) {
            token = strtok(NULL, " \n");
            if (token) fs_close(atoi(token));
        } else if (strcmp(token, "seek") == 0) {
            char *t1 = strtok(NULL, " \n");
            char *t2 = strtok(NULL, " \n");
            if (t1 && t2) fs_seek(atoi(t1), atoi(t2));
        } else if (strcmp(token, "write") == 0) {
            char *t1 = strtok(NULL, " \n");
            char *t2 = strtok(NULL, " \n");
            if (t1 && t2) {
                int fd = atoi(t1);
                int size = atoi(t2);
                char data[1024];
                fgets(data, sizeof(data), stdin);
                data[strcspn(data, "\n")] = 0;
                fs_write(fd, size, data);
            }
        } else if (strcmp(token, "read") == 0) {
            char *t1 = strtok(NULL, " \n");
            char *t2 = strtok(NULL, " \n");
            if (t1 && t2) {
                int fd = atoi(t1);
                int size = atoi(t2);
                char *buf = malloc(size + 1);
                memset(buf, 0, size + 1);
                fs_read(fd, size, buf);
                printf("%s\n", buf);
                free(buf);
            }
        } else if (strcmp(token, "truncate") == 0) {
            char *t1 = strtok(NULL, " \n");
            char *t2 = strtok(NULL, " \n");
            if (t1 && t2) fs_truncate(t1, atoi(t2));
        } else if (strcmp(token, "exit") == 0) {
            break;
        } else {
            printf("Невідома команда.\n");
        }
    }
    return 0;
}