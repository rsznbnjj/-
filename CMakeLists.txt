cmake_minimum_required(VERSION 3.14)
project(gomoku LANGUAGES CXX)

option(BUILD_CLIENT "Build Qt client" ON)
option(BUILD_SERVER "Build server (requires Linux/Unix)" OFF)

if(BUILD_CLIENT)
    add_subdirectory(client)
    add_subdirectory(gomoku_client_gui)

    # Quick protocol test (no Qt dependency, raw socket)
    add_executable(test_connection test_connection.cpp)
    target_link_libraries(test_connection ws2_32)
endif()

if(BUILD_SERVER)
    add_subdirectory(server)
endif()
