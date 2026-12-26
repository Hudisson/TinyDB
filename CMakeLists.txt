cmake_minimum_required(VERSION 3.28)

project(
    TinyDB
    VERSION 0.1.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)


add_library(
    tinydb_lib
    src/version.cpp
    src/storage/page.cpp
    src/storage/disk_manager.cpp
    src/storage/lru_replacer.cpp
    src/storage/buffer_pool_manager.cpp
    src/storage/slotted_page.cpp
    src/key_value.cpp
    src/storage/heap_file.cpp
    src/database.cpp
    src/command_parser.cpp
    src/document.cpp
)


target_include_directories(
    tinydb_lib
    PUBLIC
        ${PROJECT_SOURCE_DIR}/include
)


target_compile_options(
    tinydb_lib
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)


add_executable(
    tinydb
    src/main.cpp
)


target_link_libraries(
    tinydb
    PRIVATE
        tinydb_lib
)


enable_testing()

add_subdirectory(tests)