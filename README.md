# TCP and UDP sockets in C

A personal network programming project in C with the POSIX sockets API, following on from the **Introduction to Computer Networks** course of the BSc in Electronics Engineering at Instituto Superior Técnico (IST).

It has two client-server applications that show the practical differences between **TCP** (connection-oriented, reliable, byte stream) and **UDP** (connectionless, no guarantees, datagrams).

## 1. Multi-client TCP chat

`tcp/servidor_chat.c` · `tcp/cliente_chat.c`

- The server handles **several clients in a single thread** with `select()`, without blocking on any of them.
- Each client's messages are broadcast to all the others.
- TCP is a byte stream, not a message stream: a line can arrive split or merged with others. The server therefore keeps one buffer per client and only processes complete lines (separated by `\n`).
- Commands: `/nick <name>`, `/lista` (list users) and `/sair` (quit).
- The server survives abrupt disconnections (`SIGPIPE` ignored and `send` repeated until everything is sent).
- The client also uses `select()` to read from the keyboard and the socket at the same time.

```
$ ./tcp/servidor_chat 5555
$ ./tcp/cliente_chat localhost 5555      # in one or more terminals
* Bem-vindo! Comandos: /nick <nome>, /lista, /sair
/nick Ana
* anonimo4 passou a chamar-se Ana
* Bruno entrou no chat
[Bruno] Olá Ana
/lista
* Ligados: Ana Bruno
```

## 2. Ping over UDP

`udp/servidor_eco.c` · `udp/cliente_ping.c`

- The echo server returns each datagram to its sender. It can **simulate packet loss** with a percentage given on the command line.
- The client sends numbered packets with their send time and waits for each reply with a **timeout** (`SO_RCVTIMEO`).
- Sequence numbers are used to ignore late replies to earlier packets, because UDP guarantees neither delivery nor order.
- At the end it shows the **loss rate** and the **minimum, average and maximum RTT**, like `ping`.

```
$ ./udp/servidor_eco 6000 30              # 30% simulated loss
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

*(The programs' messages are in Portuguese.)*

## Build

Works on Linux and macOS:

```
make
```

## Concepts

`socket`, `bind`, `listen`, `accept`, `connect`, `send`/`recv`, `sendto`/`recvfrom`, multiplexing with `select`, `getaddrinfo`, network byte order (`htons`/`htonl`), socket timeouts and message framing over TCP.
