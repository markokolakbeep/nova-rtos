CC ?= gcc
CFLAGS ?= -Wall -Wextra -Wno-unused-parameter -O2 -g -pthread -std=c11
INCLUDES = -Iinclude -Ikernel/include -Iapp
LDFLAGS = -pthread -lm

# Toolchain discovery: uses whatever is on PATH. Override with
# `make ARM_GCC=/path/to/arm-none-eabi-gcc QEMU_ARM=/path/to/qemu-system-arm`
ARM_GCC ?= $(shell which arm-none-eabi-gcc 2>/dev/null || echo arm-none-eabi-gcc)
QEMU_ARM ?= $(shell which qemu-system-arm 2>/dev/null || echo qemu-system-arm)

ARM_CFLAGS = -mcpu=cortex-m3 -mthumb -O2 -g -Wall -Wextra -Wno-unused-parameter \
             -Iinclude -Ikernel/include -Ikernel/port/cortex_m -Iapp \
             -T bsp/qemu_cortex_m3/linker.ld -nostartfiles \
             --specs=nano.specs --specs=nosys.specs -u _printf_float

BUILD_DIR = build
BIN_DEMO = $(BUILD_DIR)/rtos_demo
BIN_TEST = $(BUILD_DIR)/rtos_test
BIN_QEMU = $(BUILD_DIR)/rtos_qemu.elf
BIN_QEMU_TEST = $(BUILD_DIR)/rtos_qemu_test.elf

# Host Simulator Sources
KERNEL_POSIX_SRCS = \
	kernel/src/rtos_task.c \
	kernel/src/rtos_queue.c \
	kernel/src/rtos_mutex.c \
	kernel/src/port_posix.c

# Bare-Metal ARM Cortex-M Sources
KERNEL_ARM_SRCS = \
	bsp/qemu_cortex_m3/startup.c \
	bsp/qemu_cortex_m3/bsp_qemu.c \
	kernel/src/rtos_task.c \
	kernel/src/rtos_queue.c \
	kernel/src/rtos_mutex.c \
	kernel/port/cortex_m/port_cm.c \
	app/main.c \
	app/tasks_demo.c

KERNEL_ARM_TEST_SRCS = \
	bsp/qemu_cortex_m3/startup.c \
	bsp/qemu_cortex_m3/bsp_qemu.c \
	kernel/src/rtos_task.c \
	kernel/src/rtos_queue.c \
	kernel/src/rtos_mutex.c \
	kernel/port/cortex_m/port_cm.c \
	tests/test_kernel.c

APP_SRCS = \
	app/main.c \
	app/tasks_demo.c \
	app/bsp_posix.c

TEST_SRCS = \
	tests/test_kernel.c \
	app/bsp_posix.c

KERNEL_POSIX_OBJS = $(patsubst %.c, $(BUILD_DIR)/%.o, $(KERNEL_POSIX_SRCS))
APP_OBJS = $(patsubst %.c, $(BUILD_DIR)/%.o, $(APP_SRCS))
TEST_OBJS = $(patsubst %.c, $(BUILD_DIR)/%.o, $(TEST_SRCS))

.PHONY: all run test clean help qemu qemu-build

all: $(BIN_DEMO) $(BIN_TEST)

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(BIN_DEMO): $(KERNEL_POSIX_OBJS) $(APP_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) $^ $(LDFLAGS) -o $@
	@echo "\033[32mBuilt $(BIN_DEMO) successfully!\033[0m"

$(BIN_TEST): $(KERNEL_POSIX_OBJS) $(TEST_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) $^ $(LDFLAGS) -o $@
	@echo "\033[32mBuilt $(BIN_TEST) successfully!\033[0m"

$(BIN_QEMU): $(KERNEL_ARM_SRCS)
	@mkdir -p $(BUILD_DIR)
	@echo "\033[36mCompiling NovaRTOS for ARM Cortex-M3 (QEMU)...\033[0m"
	$(ARM_GCC) $(ARM_CFLAGS) $^ -o $@
	@echo "\033[32mBuilt $(BIN_QEMU) successfully!\033[0m"

$(BIN_QEMU_TEST): $(KERNEL_ARM_TEST_SRCS)
	@mkdir -p $(BUILD_DIR)
	@echo "\033[36mCompiling NovaRTOS Test Suite for ARM Cortex-M3 (QEMU)...\033[0m"
	$(ARM_GCC) $(ARM_CFLAGS) $^ -o $@
	@echo "\033[32mBuilt $(BIN_QEMU_TEST) successfully!\033[0m"

qemu-build: $(BIN_QEMU) $(BIN_QEMU_TEST)

qemu: $(BIN_QEMU)
	@./scripts/run_qemu.py

qemu-test: $(BIN_QEMU_TEST)
	@echo "\033[36mRunning NovaRTOS Test Suite in QEMU (Cortex-M3)...\033[0m"
	$(QEMU_ARM) -M lm3s6965evb -nographic --semihosting -kernel $(BIN_QEMU_TEST)

run: $(BIN_DEMO)
	@echo "\033[36mRunning NovaRTOS Host Demo...\033[0m"
	@./$(BIN_DEMO)

test: $(BIN_TEST)
	@echo "\033[36mRunning NovaRTOS Test Suite...\033[0m"
	@./$(BIN_TEST)

clean:
	rm -rf $(BUILD_DIR)
	@echo "Cleaned build artifacts."

help:
	@echo "NovaRTOS Makefile Targets:"
	@echo "  make            - Build host simulator demo and test suite"
	@echo "  make run        - Build and run host demo application"
	@echo "  make test       - Build and run host test suite"
	@echo "  make qemu-build - Compile bare-metal ELF for ARM Cortex-M3"
	@echo "  make qemu       - Run bare-metal RTOS in QEMU (Stellaris LM3S6965)"
	@echo "  make clean      - Remove build artifacts"
