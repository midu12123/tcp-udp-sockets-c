# Sockets TCP e UDP em C

Projeto pessoal de programação de redes em C com a API de sockets POSIX, no seguimento da cadeira de **Introdução às Redes de Computadores** da Licenciatura em Engenharia Eletrónica (LEE) do Instituto Superior Técnico.

São duas aplicações cliente-servidor que mostram as diferenças práticas entre **TCP** (com ligação, fiável, fluxo de bytes) e **UDP** (sem ligação, sem garantias, datagramas).

## 1. Chat TCP com vários clientes

`tcp/servidor_chat.c` · `tcp/cliente_chat.c`

- O servidor atende **vários clientes numa só thread** com `select()`, sem bloquear em nenhum deles.
- As mensagens de cada cliente são reenviadas (broadcast) para todos os outros.
- O TCP é um fluxo de bytes, não de mensagens: uma linha pode chegar partida ou juntada com outras. Por isso o servidor guarda um buffer por cliente e só processa as linhas completas (separadas por `\n`).
- Comandos: `/nick <nome>`, `/lista` e `/sair`.
- O servidor lida com desligações abruptas sem ir abaixo (`SIGPIPE` ignorado e `send` repetido até enviar tudo).
- O cliente também usa `select()` para ler do teclado e do socket ao mesmo tempo.

```
$ ./tcp/servidor_chat 5555
$ ./tcp/cliente_chat localhost 5555      # num ou mais terminais
* Bem-vindo! Comandos: /nick <nome>, /lista, /sair
/nick Ana
* anonimo4 passou a chamar-se Ana
* Bruno entrou no chat
[Bruno] Olá Ana
/lista
* Ligados: Ana Bruno
```

## 2. Ping sobre UDP

`udp/servidor_eco.c` · `udp/cliente_ping.c`

- O servidor de eco devolve cada datagrama ao remetente. Pode **simular perda de pacotes** com uma percentagem dada na linha de comandos.
- O cliente envia pacotes numerados com a hora de envio e espera pela resposta com um **tempo limite** (`SO_RCVTIMEO`).
- Os números de sequência servem para ignorar respostas atrasadas de pacotes anteriores, porque o UDP não garante entrega nem ordem.
- No fim mostra a **taxa de perda** e o **RTT mínimo, médio e máximo**, como o `ping`.

```
$ ./udp/servidor_eco 6000 30              # 30% de perda simulada
$ ./udp/cliente_ping localhost 6000 10
PING UDP localhost:6000, 10 pacotes
resposta de localhost: seq=1 rtt=0.433 ms
seq=2: sem resposta (tempo esgotado)
resposta de localhost: seq=3 rtt=0.182 ms
...
--- estatísticas ---
10 enviados, 5 recebidos, 50.0% de perda
rtt min/média/máx = 0.171/0.239/0.433 ms
```

## Compilar

Funciona em Linux e macOS:

```
make
```

## Conceitos

`socket`, `bind`, `listen`, `accept`, `connect`, `send`/`recv`, `sendto`/`recvfrom`, multiplexagem com `select`, `getaddrinfo`, ordem de bytes de rede (`htons`/`htonl`), tempos limite em sockets e enquadramento de mensagens sobre TCP.
