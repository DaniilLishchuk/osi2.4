cmake_minimum_required(VERSION 3.16)
project(counter24 LANGUAGES C)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
    message(FATAL_ERROR "Select a Linux x86-64 toolchain (e.g. Ubuntu in WSL2).")
endif()

find_package(Threads REQUIRED)
add_executable(counter24
    counter.c
    mutex/mutex.c
    spinlock/spinlock.c
    pthread_baseline/pthread_mutex.c
)
target_include_directories(counter24 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(counter24 PRIVATE c_std_11)
target_compile_definitions(counter24 PRIVATE _GNU_SOURCE)
target_compile_options(counter24 PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(counter24 PRIVATE Threads::Threads)

option(CHECK_RACES "Instrument the counter with ThreadSanitizer" OFF)
if(CHECK_RACES)
    target_compile_options(counter24 PRIVATE -fsanitize=thread -fno-omit-frame-pointer -g)
    target_link_options(counter24 PRIVATE -fsanitize=thread)
endif()

enable_testing()
foreach(method IN ITEMS pthread futex spin)
    add_test(NAME single_${method} COMMAND counter24 ${method} 1 1)
    add_test(NAME shared_${method} COMMAND counter24 ${method} 8 30000)
    set_tests_properties(single_${method} shared_${method} PROPERTIES TIMEOUT 60)
endforeach()
add_test(NAME overflow COMMAND counter24 all 2 9223372036854775808)
set_tests_properties(overflow PROPERTIES WILL_FAIL TRUE)
