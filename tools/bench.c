/*
 * Round-trip latency benchmark for the echo server.
 *
 * Sends N messages of S bytes one at a time, waits for each echo,
 * and reports min / p50 / p99 / max round-trip time in microseconds.
 *
 * Usage: ./bench [host] [port] [messages] [size]
 *        ./bench 127.0.0.1 9000 10000 64
 */
#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static double now_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e6 + ts.tv_nsec / 1e3;
}

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

int main(int argc, char **argv) {
    const char *host = argc > 1 ? argv[1] : "127.0.0.1";
    int port         = argc > 2 ? atoi(argv[2]) : 9000;
    int count        = argc > 3 ? atoi(argv[3]) : 10000;
    int size         = argc > 4 ? atoi(argv[4]) : 64;
    if (port < 1 || port > 65535 || count < 1 || size < 1) {
        fprintf(stderr, "usage: %s [host] [port] [messages] [size]\n", argv[0]);
        return EXIT_FAILURE;
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return EXIT_FAILURE; }
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons((uint16_t)port);
    if (inet_pton(AF_INET, host, &addr.sin_addr) != 1) {
        fprintf(stderr, "invalid IPv4 address: %s\n", host);
        return EXIT_FAILURE;
    }
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect"); return EXIT_FAILURE;
    }

    char   *out = malloc((size_t)size), *in = malloc((size_t)size);
    double *rtt = malloc(sizeof(double) * (size_t)count);
    if (!out || !in || !rtt) { perror("malloc"); return EXIT_FAILURE; }
    memset(out, 'x', (size_t)size);

    for (int i = 0; i < count; i++) {
        double t0 = now_us();
        ssize_t sent = 0;
        while (sent < size) {
            ssize_t n = send(fd, out + sent, (size_t)(size - sent), 0);
            if (n <= 0) { perror("send"); return EXIT_FAILURE; }
            sent += n;
        }
        ssize_t got = 0;
        while (got < size) {
            ssize_t n = recv(fd, in + got, (size_t)(size - got), 0);
            if (n <= 0) { fprintf(stderr, "server closed the connection\n"); return EXIT_FAILURE; }
            got += n;
        }
        rtt[i] = now_us() - t0;
        if (memcmp(out, in, (size_t)size) != 0) {
            fprintf(stderr, "echo mismatch at message %d\n", i);
            return EXIT_FAILURE;
        }
    }

    qsort(rtt, (size_t)count, sizeof(double), cmp_double);
    printf("%d messages x %d bytes to %s:%d\n", count, size, host, port);
    printf("RTT (us): min %.1f | p50 %.1f | p99 %.1f | max %.1f\n",
           rtt[0], rtt[count / 2], rtt[(int)(count * 0.99)], rtt[count - 1]);

    close(fd);
    free(out); free(in); free(rtt);
    return EXIT_SUCCESS;
}
