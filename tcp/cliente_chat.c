/*
 * cliente_chat.c - Cliente do chat TCP.
 *
 * Usa select() para ler ao mesmo tempo do teclado e do socket, para que as
 * mensagens dos outros apareçam mesmo enquanto se está a escrever.
 *
 * Utilização: ./cliente_chat <endereço> <porto>
 */
#include <arpa/inet.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#define TAM_BUF 1024

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: %s <endereço> <porto>\n", argv[0]);
        return 1;
    }

    /* getaddrinfo aceita tanto nomes (localhost) como endereços IP */
    struct addrinfo dicas = {0}, *res;
    dicas.ai_family = AF_INET;
    dicas.ai_socktype = SOCK_STREAM;
    int erro = getaddrinfo(argv[1], argv[2], &dicas, &res);
    if (erro != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(erro));
        return 1;
    }

    int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd < 0 || connect(fd, res->ai_addr, res->ai_addrlen) < 0) {
        perror("connect");
        freeaddrinfo(res);
        return 1;
    }
    freeaddrinfo(res);

    char buf[TAM_BUF];
    for (;;) {
        fd_set leitura;
        FD_ZERO(&leitura);
        FD_SET(STDIN_FILENO, &leitura);
        FD_SET(fd, &leitura);

        if (select(fd + 1, &leitura, NULL, NULL, NULL) < 0) { perror("select"); break; }

        if (FD_ISSET(fd, &leitura)) {
            ssize_t n = recv(fd, buf, sizeof buf - 1, 0);
            if (n <= 0) {
                printf("* Ligação terminada pelo servidor\n");
                break;
            }
            buf[n] = '\0';
            fputs(buf, stdout);
            fflush(stdout);
        }

        if (FD_ISSET(STDIN_FILENO, &leitura)) {
            if (fgets(buf, sizeof buf, stdin) == NULL) {   /* Ctrl+D */
                send(fd, "/sair\n", 6, 0);
                break;
            }
            size_t len = strlen(buf);
            if (send(fd, buf, len, 0) < 0) { perror("send"); break; }
            if (strcmp(buf, "/sair\n") == 0) break;
        }
    }
    close(fd);
    return 0;
}
