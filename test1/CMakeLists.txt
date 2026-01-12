cmake_minimum_required(VERSION 3.10)
project(windows_ipc LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(ipc STATIC
    src/shared_memory.cpp
    src/event.cpp
    src/ring_buffer.cpp
    src/ipc_channel.cpp
)

target_include_directories(ipc PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_subdirectory(examples)
