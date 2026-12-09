
#include "epoll.h"
#include "server.h"
#include <sys/epoll.h>
#include <stdio.h>
#include <errno.h>
#include <signal.h>
#include <stdlib.h>

// Initialize epoll instance and register listening socket
int setup_epoll(int listening_fd)
{
    epoll_fd = epoll_create1(EPOLL_CLOEXEC);
    if (epoll_fd == -1)
    {
        perror("epoll_create1 failed");
        exit(EXIT_FAILURE);
    }

    struct epoll_event ev;
    ev.events = EPOLLIN | EPOLLET;
    ev.data.fd = listening_fd;

    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, listening_fd, &ev) == -1)
    {
        perror("epoll_ctl ADD server_fd failed");
        exit(EXIT_FAILURE);
    }

    return epoll_fd;
}