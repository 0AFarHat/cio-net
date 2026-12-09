#include "server.h"
#include "epoll.h"
#include "job_queue.h"
#include <arpa/inet.h>
#include <pthread.h>
#include <sys/epoll.h>
#include <unistd.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <netinet/in.h>
#include <signal.h>

#define MAX_EVENTS 1024
#define BUFFER_SIZE 4096

void run_server(int epoll_fd, int server_fd)
{
    struct epoll_event events[MAX_EVENTS];

    while (1)
    {
        int num_events = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);
        if (num_events == -1)
        {
            if (errno == EINTR)
                continue; // Interrupted by signal
            perror("epoll_wait failed");
            exit(EXIT_FAILURE);
        }

        for (int i = 0; i < num_events; i++)
        {
            int fd = events[i].data.fd;
            uint32_t ev = events[i].events;

            // ----------------------------------------------------
            // 1. New Client Connections on Server Listening Socket
            // ----------------------------------------------------
            if (fd == server_fd)
            {
                while (1)
                {
                    struct sockaddr_in client_addr;
                    socklen_t client_len = sizeof(client_addr);
                    int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
                    if (client_fd == -1)
                    {
                        if (errno == EAGAIN || errno == EWOULDBLOCK)
                        {
                            break; // All pending connections accepted
                        }
                        perror("accept failed");
                        break;
                    }

                    if (set_nonblocking(client_fd) == -1)
                    {
                        close(client_fd);
                        continue;
                    }

                    struct epoll_event client_ev;
                    // Monitor incoming data, edge-triggered notifications, and peer disconnects
                    client_ev.events = EPOLLIN | EPOLLET | EPOLLRDHUP;
                    client_ev.data.fd = client_fd;
                    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &client_ev) == -1)
                    {
                        perror("epoll_ctl ADD client failed");
                        close(client_fd);
                        continue;
                    }

                    const char banner[] = "[-]welcome habibi[-]\n";
                    send(client_fd, banner, sizeof(banner), 0);

                    printf("[+] Client connected: %s:%d (fd: %d)\n",
                           inet_ntoa(client_addr.sin_addr),
                           ntohs(client_addr.sin_port),
                           client_fd);
                }
            }

            // ----------------------------------------------------
            // 2. Client Socket Events (Data, Peer Hangup, Errors)
            // ----------------------------------------------------
            else
            {
                if (ev & (EPOLLRDHUP | EPOLLHUP | EPOLLERR))
                {
                    printf("[-] Client disconnected or error on fd %d\n", fd);
                    epoll_ctl(epoll_fd, EPOLL_CTL_DEL, fd, NULL);
                    close(fd);
                    continue;
                }

                if (ev & EPOLLIN)
                {
                    char buf[BUFFER_SIZE];
                    int client_closed = 0;

                    // Edge-Triggered requires reading until EAGAIN
                    while (1)
                    {
                        ssize_t nread = read(fd, buf, sizeof(buf));
                        if (nread == -1)
                        {
                            if (errno == EAGAIN || errno == EWOULDBLOCK)
                            {
                                break; // Buffer drained
                            }
                            perror("read failed");
                            client_closed = 1;
                            break;
                        }
                        else if (nread == 0)
                        {
                            // Client closed connection cleanly
                            printf("[-] Client disconnected (EOF) on fd %d\n", fd);
                            client_closed = 1;
                            break;
                        }
                        else
                        {
                            // Enqueue task for worker thread pool
                            job_queue_enqueue(thread_pool->job_queue, fd, buf, (size_t)nread);
                        }
                    }

                    if (client_closed)
                    {
                        epoll_ctl(epoll_fd, EPOLL_CTL_DEL, fd, NULL);
                        close(fd);
                    }
                }
            }
        }
    }
}

int main(void)
{
    // Ignore SIGPIPE to prevent unexpected process termination on closed client sockets
    signal(SIGPIPE, SIG_IGN);

    setup_server_socket(8989);
    setup_epoll(server_fd);
    thread_pool = thread_pool_init(THREAD_POOL_SIZE);

    printf("Server initialized with %d worker threads. Ready for traffic.\n", THREAD_POOL_SIZE);
    run_server(epoll_fd, server_fd);

    return 0;
}
