/*
 * servidor_chat.c - Servidor de chat TCP com vários clientes em simultâneo.
 *
 * Usa select() para atender todos os clientes numa só thread, sem bloquear.
 * Cada mensagem recebida é reenviada (broadcast) para os restantes clientes.
 *
 * Comandos dos clientes:
 *   /nick <nome>  muda o nome
 *   /lista        mostra quem está ligado
 *   /sair         termina a ligação
 *
 * Utilização: ./servidor_chat <porto>
 */
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#define MAX_CLIENTES 32
#define TAM_BUF      1024
#define TAM_NOME     32

typedef struct {
    int  fd;                 /* -1 se a posição estiver livre */
    char nome[TAM_NOME];
    char buf[TAM_BUF];       /* dados recebidos que ainda não formam uma linha */
    size_t usados;
} Cliente;

static Cliente clientes[MAX_CLIENTES];

/* Envia todos os bytes, mesmo que send() só envie uma parte de cada vez. */
static void enviar_tudo(int fd, const char *msg, size_t len) {
    while (len > 0) {
        ssize_t n = send(fd, msg, len, 0);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return;
        }
        msg += n;
        len -= (size_t)n;
    }
}

static void enviar(int fd, const char *msg) { enviar_tudo(fd, msg, strlen(msg)); }

/* Envia a mensagem a todos os clientes exceto ao remetente (exceto = -1 envia a todos). */
static void difundir(const char *msg, int exceto) {
    for (int i = 0; i < MAX_CLIENTES; i++)
        if (clientes[i].fd != -1 && clientes[i].fd != exceto)
            enviar(clientes[i].fd, msg);
}

static void desligar(int i) {
    char aviso[TAM_BUF];
    snprintf(aviso, sizeof aviso, "* %s saiu do chat\n", clientes[i].nome);
    printf("[servidor] %s desligou-se\n", clientes[i].nome);
    close(clientes[i].fd);
    clientes[i].fd = -1;
    difundir(aviso, -1);
}

/* Trata uma linha completa enviada pelo cliente i. Devolve 0 se o cliente pediu para sair. */
static int tratar_linha(int i, char *linha) {
    char resposta[TAM_BUF + 64];
    Cliente *c = &clientes[i];

    if (linha[0] == '\0') return 1;

    if (strncmp(linha, "/nick ", 6) == 0) {
        char novo[TAM_NOME];
        snprintf(novo, sizeof novo, "%s", linha + 6);
        if (novo[0] == '\0') {
            enviar(c->fd, "* Uso: /nick <nome>\n");
            return 1;
        }
        snprintf(resposta, sizeof resposta, "* %s passou a chamar-se %s\n", c->nome, novo);
        snprintf(c->nome, sizeof c->nome, "%s", novo);
        difundir(resposta, -1);
    } else if (strcmp(linha, "/lista") == 0) {
        enviar(c->fd, "* Ligados:");
        for (int j = 0; j < MAX_CLIENTES; j++)
            if (clientes[j].fd != -1) {
                enviar(c->fd, " ");
                enviar(c->fd, clientes[j].nome);
            }
        enviar(c->fd, "\n");
    } else if (strcmp(linha, "/sair") == 0) {
        return 0;
    } else if (linha[0] == '/') {
        enviar(c->fd, "* Comando desconhecido. Comandos: /nick <nome>, /lista, /sair\n");
    } else {
        snprintf(resposta, sizeof resposta, "[%s] %s\n", c->nome, linha);
        difundir(resposta, c->fd);
    }
    return 1;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Uso: %s <porto>\n", argv[0]);
        return 1;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);   /* registo linha a linha, mesmo redirecionado */
    signal(SIGPIPE, SIG_IGN);   /* escrever para um cliente que fechou não deve matar o servidor */

    int escuta = socket(AF_INET, SOCK_STREAM, 0);
    if (escuta < 0) { perror("socket"); return 1; }

    int sim = 1;
    setsockopt(escuta, SOL_SOCKET, SO_REUSEADDR, &sim, sizeof sim);

    struct sockaddr_in end = {0};
    end.sin_family = AF_INET;
    end.sin_addr.s_addr = htonl(INADDR_ANY);
    end.sin_port = htons((unsigned short)atoi(argv[1]));

    if (bind(escuta, (struct sockaddr *)&end, sizeof end) < 0) { perror("bind"); return 1; }
    if (listen(escuta, 8) < 0) { perror("listen"); return 1; }

    for (int i = 0; i < MAX_CLIENTES; i++) clientes[i].fd = -1;
    printf("[servidor] À escuta no porto %s\n", argv[1]);

    for (;;) {
        fd_set leitura;
        FD_ZERO(&leitura);
        FD_SET(escuta, &leitura);
        int maior = escuta;
        for (int i = 0; i < MAX_CLIENTES; i++)
            if (clientes[i].fd != -1) {
                FD_SET(clientes[i].fd, &leitura);
                if (clientes[i].fd > maior) maior = clientes[i].fd;
            }

        if (select(maior + 1, &leitura, NULL, NULL, NULL) < 0) {
            if (errno == EINTR) continue;
            perror("select");
            break;
        }

        /* Nova ligação */
        if (FD_ISSET(escuta, &leitura)) {
            struct sockaddr_in cli;
            socklen_t len = sizeof cli;
            int fd = accept(escuta, (struct sockaddr *)&cli, &len);
            if (fd >= 0) {
                int i = 0;
                while (i < MAX_CLIENTES && clientes[i].fd != -1) i++;
                if (i == MAX_CLIENTES) {
                    enviar(fd, "* Servidor cheio, tenta mais tarde\n");
                    close(fd);
                } else {
                    clientes[i].fd = fd;
                    clientes[i].usados = 0;
                    snprintf(clientes[i].nome, TAM_NOME, "anonimo%d", fd);
                    printf("[servidor] Ligação de %s:%d (%s)\n", inet_ntoa(cli.sin_addr),
                           ntohs(cli.sin_port), clientes[i].nome);
                    enviar(fd, "* Bem-vindo! Comandos: /nick <nome>, /lista, /sair\n");
                    char aviso[TAM_BUF];
                    snprintf(aviso, sizeof aviso, "* %s entrou no chat\n", clientes[i].nome);
                    difundir(aviso, fd);
                }
            }
        }

        /* Dados dos clientes ligados */
        for (int i = 0; i < MAX_CLIENTES; i++) {
            Cliente *c = &clientes[i];
            if (c->fd == -1 || !FD_ISSET(c->fd, &leitura)) continue;

            ssize_t n = recv(c->fd, c->buf + c->usados, TAM_BUF - 1 - c->usados, 0);
            if (n <= 0) { desligar(i); continue; }
            c->usados += (size_t)n;
            c->buf[c->usados] = '\0';

            /* O TCP é um fluxo de bytes: uma mensagem pode chegar partida ou juntada
               com outras, por isso separam-se as linhas pelo '\n'. */
            char *inicio = c->buf, *fim;
            int continua = 1;
            while (continua && (fim = strchr(inicio, '\n')) != NULL) {
                *fim = '\0';
                if (fim > inicio && fim[-1] == '\r') fim[-1] = '\0';
                continua = tratar_linha(i, inicio);
                inicio = fim + 1;
            }
            if (!continua) { desligar(i); continue; }

            c->usados = strlen(inicio);
            memmove(c->buf, inicio, c->usados + 1);
            if (c->usados == TAM_BUF - 1) {   /* linha demasiado longa: descarta */
                enviar(c->fd, "* Mensagem demasiado longa\n");
                c->usados = 0;
            }
        }
    }
    close(escuta);
    return 0;
}
