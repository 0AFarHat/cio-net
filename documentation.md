# I/O Server

A small Linux TCP server that uses nonblocking sockets, `epoll`, and a
four-thread worker pool. The server listens on port `8989`.

## Build and run

```sh
cmake -S . -B build
cmake --build build
./build/io_server
```

The project requires Linux, CMake 3.16 or later, a C compiler, and POSIX
threads.

## Request workflow

```mermaid
flowchart TD
    A[Start server] --> B[Create nonblocking listening socket on port 8989]
    B --> C[Create epoll instance and register listener]
    C --> D[Wait for epoll events]
    D --> E{Listener or client?}
    E -->|Listener| F[Accept clients until EAGAIN]
    F --> G[Set client nonblocking and register with epoll]
    G --> H[Send welcome banner]
    H --> D
    E -->|Client data| I[Read until EAGAIN]
    I --> J[Copy each read into the shared job queue]
    J --> K[Worker dequeues job and sends fixed response]
    K --> D
    E -->|Hangup or socket error| L[Remove client from epoll and close it]
    L --> D
```

The listener and client sockets are monitored in edge-triggered mode, so
pending accepts and readable client data are drained until `EAGAIN` or
`EWOULDBLOCK`. The main event loop owns accepting, reading, and closing sockets.
Workers process queued reads concurrently; each queued read causes a worker to
send the fixed `hello habibi` response. The received payload is copied into the
job but is not echoed or otherwise interpreted.

## Source files

- `main.c` starts the server and runs the `epoll` event loop.
- `server.c` creates/configures the listening TCP socket and provides the
  nonblocking helper.
- `epoll.c` creates the `epoll` instance and registers the listening socket.
- `job-queue.c` implements the synchronized job queue and worker threads.
- `server.h`, `epoll.h`, and `job_queue.h` declare interfaces shared between
  modules.
- `CMakeLists.txt` configures the executable and links POSIX threads.
