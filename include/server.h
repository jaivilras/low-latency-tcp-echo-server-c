#ifndef SERVER_H
#define SERVER_H

#define DEFAULT_PORT 9000
#define BUFFER_SIZE  4096   /* bytes read per call, and per-connection buffer */
#define MAX_EVENTS   256    /* events handled per epoll_wait() call */
#define BACKLOG      SOMAXCONN

#endif /* SERVER_H */
