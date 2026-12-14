# Low-Latency TCP Echo Server (C)

A single-threaded, event-driven TCP echo server written in C. It uses
`epoll` and non-blocking sockets to serve many clients at once from one
thread, and disables Nagle's algorithm (`TCP_NODELAY`) so small messages
are echoed back with minimal delay.

Built as a learning project for high-performance network programming on Linux.

## Features

- **Event-driven I/O** with `epoll` — one thread, many concurrent clients
- **Non-blocking sockets** throughout; accepts and reads are drained in a loop
- **`TCP_NODELAY`** on every connection to minimise round-trip latency
- **Backpressure handling** — partial writes are buffered and retried on
  `EPOLLOUT` instead of blocking or dropping data
- **Clean shutdown** on `SIGINT` / `SIGTERM`
- Includes a **latency benchmark** client

## Requirements

- Linux (uses `epoll`, `accept4`)
- GCC or Clang, and `make`

> Note: this server relies on Linux-specific APIs and does not build on macOS.
> The commands below build and run it in a Linux container if you are not on Linux.

## Build

```bash
make
```

This produces two binaries: `echo_server` and `bench`.

## Usage

Start the server (default port 9000):

```bash
./echo_server          # listen on 9000
./echo_server 8080     # listen on 8080
```

Test it with netcat — anything you type is echoed back:

```bash
nc 127.0.0.1 9000
```

## Benchmark

`bench` opens a connection, sends N messages of S bytes one at a time,
waits for each echo, and reports the round-trip latency distribution:

```bash
./bench [host] [port] [messages] [size]
./bench 127.0.0.1 9000 20000 64
```

Example output:

```
20000 messages x 64 bytes to 127.0.0.1:9000
RTT (us): min 9.3 | p50 31.9 | p99 53.2 | max 167.6
```

(Numbers are from a loopback run inside a container and will vary by machine;
they measure the full send → echo → receive round trip.)

## Project structure

```
include/server.h   configuration constants
src/server.c       the epoll-based server
tools/bench.c      round-trip latency benchmark client
Makefile
```

## Possible extensions

- TLS support (OpenSSL)
- Multiple acceptor threads with `SO_REUSEPORT`
- Edge-triggered epoll (`EPOLLET`)
- Configurable protocol instead of plain echo

## License

MIT — see [LICENSE](LICENSE).
