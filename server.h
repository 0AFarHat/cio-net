#ifndef SERVER_H
#define SERVER_H

#define THREAD_POOL_SIZE 4

extern int server_fd;
extern int epoll_fd;

int set_nonblocking(int fd);
void setup_server_socket(int port);

#endif
