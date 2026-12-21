cmake_minimum_required(VERSION 4.0)
project(P0 C)

set(CMAKE_C_STANDARD 11)

add_executable(P0 p3.c
        lista.h
        lista.c
        historic.h
        historic.c
        memoria.c
        memoria.h
        procesos.h
        procesos.c
)
