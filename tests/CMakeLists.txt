include(FetchContent)


FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
)


FetchContent_MakeAvailable(googletest)


add_executable(
    tinydb_tests
    tinydb_test.cpp
    storage/page_test.cpp
    storage/disk_manager_test.cpp
    storage/lru_replacer_test.cpp
    storage/buffer_pool_manager_test.cpp
    storage/slotted_page_test.cpp
    key_value_test.cpp
    storage/heap_file_test.cpp
    database_test.cpp
    command_parser_test.cpp
    document_test.cpp
)


target_link_libraries(
    tinydb_tests
    PRIVATE
        tinydb_lib
        GTest::gtest_main
)


include(GoogleTest)

gtest_discover_tests(tinydb_tests)