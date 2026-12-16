/*
 * servidor_eco.c - Servidor de eco UDP.
 *
 * Devolve cada datagrama recebido ao remetente, sem alterações. Pode simular
 * perda de pacotes, para testar como o cliente lida com datagramas perdidos.
 *
 * Utilização: ./servidor_eco <porto> [percentagem_de_perda]
 */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define TAM_BUF 1500

int main(int argc, char *argv[]) {
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Uso: %s <porto> [percentagem_de_perda]\n", argv[0]);
        return 1;
    }
    int perda = (argc == 3) ? atoi(argv[2]) : 0;
    setvbuf(stdout, NULL, _IOLBF, 0);
    srand((unsigned)time(NULL));

    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) { perror("socket"); return 1; }

    struct sockaddr_in end = {0};
    end.sin_family = AF_INET;
    end.sin_addr.s_addr = htonl(INADDR_ANY);
    end.sin_port = htons((unsigned short)atoi(argv[1]));
    if (bind(fd, (struct sockaddr *)&end, sizeof end) < 0) { perror("bind"); return 1; }

    printf("[eco] À escuta no porto UDP %s (perda simulada: %d%%)\n", argv[1], perda);

    char buf[TAM_BUF];
    for (;;) {
        struct sockaddr_in cli;
        socklen_t len = sizeof cli;
        /* Ao contrário do TCP, não há ligação: cada recvfrom diz de quem veio o datagrama */
        ssize_t n = recvfrom(fd, buf, sizeof buf, 0, (struct sockaddr *)&cli, &len);
        if (n < 0) { perror("recvfrom"); continue; }

        if (rand() % 100 < perda) {
            printf("[eco] %zd bytes de %s:%d -> descartado (perda simulada)\n", n,
                   inet_ntoa(cli.sin_addr), ntohs(cli.sin_port));
            continue;
        }
        sendto(fd, buf, (size_t)n, 0, (struct sockaddr *)&cli, len);
    }
}
