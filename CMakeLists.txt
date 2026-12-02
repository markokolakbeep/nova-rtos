cmake_minimum_required(VERSION 3.10)
project(NovaRTOS C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Compiler warnings and optimization flags
add_compile_options(-Wall -Wextra -Wno-unused-parameter -O2 -g -pthread)

# Include directories
include_directories(
    include
    kernel/include
    app
)

# Common RTOS Kernel Sources (POSIX Host Simulator)
set(RTOS_KERNEL_SRCS
    kernel/src/rtos_task.c
    kernel/src/rtos_queue.c
    kernel/src/rtos_mutex.c
    kernel/src/port_posix.c
)

# Demo Application Executable
add_executable(rtos_demo
    app/main.c
    app/tasks_demo.c
    app/bsp_posix.c
    ${RTOS_KERNEL_SRCS}
)

target_link_libraries(rtos_demo
    pthread
    m
)

# Verification Test Executable
add_executable(rtos_test
    tests/test_kernel.c
    app/bsp_posix.c
    ${RTOS_KERNEL_SRCS}
)

target_link_libraries(rtos_test
    pthread
    m
)

# Enable testing with ctest
enable_testing()
add_test(NAME KernelTests COMMAND rtos_test)
