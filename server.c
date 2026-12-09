#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "server.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <fcntl.h>

int server_fd;
int epoll_fd;

// Set a file descriptor to non-blocking mode
int set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    printf("-flags %d", flags);
    if (flags == -1)
    {
        perror("fcntl F_GETFL failed");
        return -1;
    }
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1)
    {
        perror("fcntl F_SETFL non-blocking failed");
        return -1;
    }
    return 0;
}

// Initialize and bind the listening server socket
void setup_server_socket(int port)
{
    struct sockaddr_in addr;

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1)
    {
        perror("socket creation failed");
        exit(EXIT_FAILURE);
    }

    // Enable SO_REUSEADDR to avoid "Address already in use" errors during restart
    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1)
    {
        perror("setsockopt SO_REUSEADDR failed");
        exit(EXIT_FAILURE);
    }

    // Set listening socket to non-blocking
    if (set_nonblocking(server_fd) == -1)
    {
        exit(EXIT_FAILURE);
    }
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1)
    {
        perror("bind failed");
        exit(EXIT_FAILURE);
    }

    // Use SOMAXCONN for the TCP backlog queue length
    if (listen(server_fd, SOMAXCONN) == -1)
    {
        perror("listen failed");
        exit(EXIT_FAILURE);
    }

    printf("Server listening on port %d (backlog: %d)...\n", port, SOMAXCONN);
}