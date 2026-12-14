/*
 * Low-latency TCP echo server.
 *
 * Single-threaded, event-driven (epoll), non-blocking sockets.
 * Serves many clients at once and disables Nagle's algorithm (TCP_NODELAY)
 * so small messages are echoed back immediately.
 *
 * Usage: ./echo_server [port]
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

#include "server.h"

/* Per-connection state. Bytes that could not be written yet stay in buf. */
struct conn {
    int    fd;
    char   buf[BUFFER_SIZE];
    size_t len;   /* bytes pending to send */
    size_t off;   /* bytes of buf already sent */
};

static volatile sig_atomic_t running = 1;

static void on_signal(int sig) { (void)sig; running = 0; }

static int create_listener(int port) {
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
    if (fd < 0) { perror("socket"); return -1; }

    int one = 1;
    /* Each option needs its own call: they are option names, not flags. */
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one)) < 0)
        perror("setsockopt(SO_REUSEADDR)");

    struct sockaddr_in addr = {0};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port        = htons((uint16_t)port);

    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind"); close(fd); return -1;
    }
    if (listen(fd, BACKLOG) < 0) {
        perror("listen"); close(fd); return -1;
    }
    return fd;
}

static void close_conn(int epfd, struct conn *c) {
    epoll_ctl(epfd, EPOLL_CTL_DEL, c->fd, NULL);
    close(c->fd);
    free(c);
}

static void accept_all(int epfd, int lfd) {
    for (;;) {
        int cfd = accept4(lfd, NULL, NULL, SOCK_NONBLOCK);
        if (cfd < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
                perror("accept4");
            return;
        }

        int one = 1;
        setsockopt(cfd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));

        struct conn *c = calloc(1, sizeof(*c));
        if (!c) { close(cfd); continue; }
        c->fd = cfd;

        struct epoll_event ev = { .events = EPOLLIN | EPOLLRDHUP, .data.ptr = c };
        if (epoll_ctl(epfd, EPOLL_CTL_ADD, cfd, &ev) < 0) {
            perror("epoll_ctl(ADD)");
            close(cfd);
            free(c);
        }
    }
}

/* Try to send pending bytes. Returns 0 when drained, 1 if blocked, -1 on error. */
static int flush_conn(struct conn *c) {
    while (c->off < c->len) {
        ssize_t n = send(c->fd, c->buf + c->off, c->len - c->off, MSG_NOSIGNAL);
        if (n > 0) { c->off += (size_t)n; continue; }
        if (n < 0 && errno == EINTR) continue;
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return 1;
        return -1;
    }
    c->off = c->len = 0;
    return 0;
}

static void handle_client(int epfd, struct conn *c, uint32_t events) {
    if (events & (EPOLLERR | EPOLLHUP)) { close_conn(epfd, c); return; }

    /* Finish an earlier partial write before reading more (backpressure). */
    if (c->len > 0) {
        int r = flush_conn(c);
        if (r < 0) { close_conn(epfd, c); return; }
        if (r > 0) return;  /* still blocked, wait for EPOLLOUT */
        struct epoll_event ev = { .events = EPOLLIN | EPOLLRDHUP, .data.ptr = c };
        epoll_ctl(epfd, EPOLL_CTL_MOD, c->fd, &ev);
    }

    for (;;) {
        ssize_t n = recv(c->fd, c->buf, sizeof(c->buf), 0);
        if (n == 0) { close_conn(epfd, c); return; }           /* peer closed */
        if (n < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK) return; /* drained */
            close_conn(epfd, c); return;
        }

        c->len = (size_t)n;
        c->off = 0;
        int r = flush_conn(c);
        if (r < 0) { close_conn(epfd, c); return; }
        if (r > 0) {
            /* Socket buffer full: wait until writable, stop reading meanwhile. */
            struct epoll_event ev = { .events = EPOLLOUT | EPOLLRDHUP, .data.ptr = c };
            epoll_ctl(epfd, EPOLL_CTL_MOD, c->fd, &ev);
            return;
        }
    }
}

int main(int argc, char **argv) {
    int port = DEFAULT_PORT;
    if (argc > 1) {
        char *end;
        long p = strtol(argv[1], &end, 10);
        if (*end != '\0' || p < 1 || p > 65535) {
            fprintf(stderr, "usage: %s [port]\n", argv[0]);
            return EXIT_FAILURE;
        }
        port = (int)p;
    }

    struct sigaction sa = { .sa_handler = on_signal };
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    int lfd = create_listener(port);
    if (lfd < 0) return EXIT_FAILURE;

    int epfd = epoll_create1(0);
    if (epfd < 0) { perror("epoll_create1"); close(lfd); return EXIT_FAILURE; }

    /* data.ptr == NULL marks the listening socket. */
    struct epoll_event lev = { .events = EPOLLIN, .data.ptr = NULL };
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, lfd, &lev) < 0) {
        perror("epoll_ctl(listener)"); return EXIT_FAILURE;
    }

    printf("Echo server listening on port %d\n", port);
    fflush(stdout);

    struct epoll_event events[MAX_EVENTS];
    while (running) {
        int n = epoll_wait(epfd, events, MAX_EVENTS, -1);
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("epoll_wait");
            break;
        }
        for (int i = 0; i < n; i++) {
            if (events[i].data.ptr == NULL)
                accept_all(epfd, lfd);
            else
                handle_client(epfd, events[i].data.ptr, events[i].events);
        }
    }

    printf("\nShutting down.\n");
    close(epfd);
    close(lfd);
    return EXIT_SUCCESS;
}
