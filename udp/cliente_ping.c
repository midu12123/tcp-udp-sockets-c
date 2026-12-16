/*
 * cliente_ping.c - "Ping" sobre UDP.
 *
 * Envia N datagramas numerados para um servidor de eco e espera pela resposta
 * de cada um, com um tempo limite. No fim mostra a taxa de perda e o RTT
 * (tempo de ida e volta) mínimo, médio e máximo, tal como o comando ping.
 *
 * O UDP não garante entrega nem ordem, por isso cada pacote leva um número de
 * sequência: as respostas atrasadas de pacotes anteriores são ignoradas.
 *
 * Utilização: ./cliente_ping <endereço> <porto> [n_pacotes]
 */
#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#define TIMEOUT_MS 1000

typedef struct {
    uint32_t seq;        /* número de sequência (ordem de rede) */
    uint64_t enviado_us; /* instante de envio em microssegundos */
} Pacote;

static uint64_t agora_us(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
}

int main(int argc, char *argv[]) {
    if (argc < 3 || argc > 4) {
        fprintf(stderr, "Uso: %s <endereço> <porto> [n_pacotes]\n", argv[0]);
        return 1;
    }
    int total = (argc == 4) ? atoi(argv[3]) : 10;

    struct addrinfo dicas = {0}, *res;
    dicas.ai_family = AF_INET;
    dicas.ai_socktype = SOCK_DGRAM;
    int erro = getaddrinfo(argv[1], argv[2], &dicas, &res);
    if (erro != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(erro));
        return 1;
    }

    int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd < 0) { perror("socket"); return 1; }

    /* Tempo limite de receção: recvfrom devolve erro se não chegar nada a tempo */
    struct timeval tv = { TIMEOUT_MS / 1000, (TIMEOUT_MS % 1000) * 1000 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);

    int recebidos = 0;
    double rtt_min = 1e9, rtt_max = 0, rtt_soma = 0;

    printf("PING UDP %s:%s, %d pacotes\n", argv[1], argv[2], total);
    for (int seq = 1; seq <= total; seq++) {
        Pacote p = { htonl((uint32_t)seq), agora_us() };
        if (sendto(fd, &p, sizeof p, 0, res->ai_addr, res->ai_addrlen) < 0) {
            perror("sendto");
            break;
        }

        /* Espera pela resposta com este número de sequência até ao fim do tempo limite */
        uint64_t limite = p.enviado_us + TIMEOUT_MS * 1000u;
        int respondeu = 0;
        while (!respondeu && agora_us() < limite) {
            Pacote r;
            ssize_t n = recvfrom(fd, &r, sizeof r, 0, NULL, NULL);
            if (n < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) break;   /* tempo esgotado */
                if (errno == EINTR) continue;
                perror("recvfrom");
                break;
            }
            if (n != (ssize_t)sizeof r || ntohl(r.seq) != (uint32_t)seq) continue;   /* resposta antiga */

            double rtt = (double)(agora_us() - r.enviado_us) / 1000.0;
            printf("resposta de %s: seq=%d rtt=%.3f ms\n", argv[1], seq, rtt);
            recebidos++;
            rtt_soma += rtt;
            if (rtt < rtt_min) rtt_min = rtt;
            if (rtt > rtt_max) rtt_max = rtt;
            respondeu = 1;
        }
        if (!respondeu) printf("seq=%d: sem resposta (tempo esgotado)\n", seq);

        if (seq < total) usleep(200000);   /* 200 ms entre pacotes */
    }
    freeaddrinfo(res);
    close(fd);

    printf("\n--- estatísticas ---\n");
    printf("%d enviados, %d recebidos, %.1f%% de perda\n", total, recebidos,
           total ? 100.0 * (total - recebidos) / total : 0.0);
    if (recebidos > 0)
        printf("rtt min/média/máx = %.3f/%.3f/%.3f ms\n", rtt_min, rtt_soma / recebidos, rtt_max);
    return 0;
}
