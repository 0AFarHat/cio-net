cmake_minimum_required(VERSION 3.16)

project(io_server LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

find_package(Threads REQUIRED)

add_executable(io_server
    main.c
    server.c
    epoll.c
    job-queue.c
)

target_include_directories(io_server PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(io_server PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)
target_link_libraries(io_server PRIVATE Threads::Threads)
