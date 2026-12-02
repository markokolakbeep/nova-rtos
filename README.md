# NovaRTOS

NovaRTOS is a small preemptive real-time operating system written in C. It has no external dependencies. It runs on an ARM Cortex-M3 (emulated in QEMU) and as a regular program on Linux or macOS, so application code can be tested on a PC before it goes onto hardware.

---

## Features

- **Preemptive Priority Scheduler**: Strict priority-based preemptive scheduling with configurable round-robin time-slicing among equal-priority tasks.
- **Inter-Process Communication (IPC)**:
  - **FIFO Message Queues**: Thread-safe buffered messaging with fine-grained timeouts (`RTOS_NO_WAIT`, `RTOS_WAIT_FOREVER`, or custom ms).
  - **Recursive Mutexes**: Reentrant mutexes featuring **Priority Inheritance** to prevent priority inversion bugs.
  - **Semaphores**: Counting and binary synchronization primitives.
- **Timing & Delays**: Deterministic tick-based delays (`rtos_delay_ms`, `rtos_delay_ticks`).
- **Dual Architecture Support**:
  - **POSIX Host Simulation**: Develop, run, test, and debug your embedded application logic directly on Linux/macOS with native tools (`gdb`, `valgrind`).
  - **ARM Cortex-M Hardware Reference**: Drop-in port structure using ARM Cortex-M SysTick and PendSV exception mechanisms for physical microcontrollers (e.g., STM32, RP2040).
- **Unit Test Suite**: Built-in verification testing covering scheduling delays, queue FIFO ordering, timeouts, mutex reentrancy, and semaphore counting.

---

## Project Architecture

```
nova-rtos/
├── CMakeLists.txt              # CMake build configuration
├── Makefile                    # Direct Makefile for fast make/run/test workflow
├── README.md                   # Project documentation
│
├── include/                    # Public API Headers
│   ├── rtos.h                  # Master API header (tasks, queues, mutexes, timing)
│   ├── rtos_config.h           # Configuration (tick rate, max tasks, priorities)
│   ├── rtos_types.h            # Status codes, handles, and enum definitions
│   └── bsp.h                   # Board Support Package hardware abstraction
│
├── kernel/                     # Operating System Kernel
│   ├── include/
│   │   ├── kernel_internal.h   # Task Control Block (TCB) & internal kernel state
│   │   └── port.h              # Hardware Port Abstraction Layer interface
│   ├── src/
│   │   ├── rtos_task.c         # Task scheduler, context selection, delays
│   │   ├── rtos_queue.c        # Thread-safe ring buffer queues & semaphores
│   │   ├── rtos_mutex.c        # Recursive mutex with priority inheritance
│   │   └── port_posix.c        # Native Linux/POSIX simulation port
│   └── port/
│       └── cortex_m/           # Bare-metal ARM Cortex-M port reference
│           ├── port_cm.h
│           └── port_cm.c
│
├── app/                        # Application Code & Demo Tasks
│   ├── main.c                  # System boot, RTOS initialization, scheduler start
│   ├── tasks_demo.h            # Telemetry structures & demo task declarations
│   ├── tasks_demo.c            # Heartbeat, Sensor Producer, Processor, Monitor
│   └── bsp_posix.c             # Simulated hardware drivers (LEDs, ADC sensor, console)
│
└── tests/
    └── test_kernel.c           # Automated verification test suite (27 assertions)
```

---

## Quick Start

### 1. Build and Run Demo

You can build and run the demo immediately with standard `make`:

```bash
# Build and run the multi-tasking demonstration
make run
```

Or using **CMake**:

```bash
cmake -B build
cmake --build build
./build/rtos_demo
```

### 2. Run Kernel Test Suite (Host)

Execute the built-in self-test suite to verify scheduler and IPC functionality on Linux:

```bash
make test
```

Or with CTest:
```bash
ctest --test-dir build --output-on-failure
```

### 3. Run Bare-Metal in QEMU (ARM Cortex-M3)

NovaRTOS includes a fully functional bare-metal port for the **Stellaris LM3S6965EVB** (ARM Cortex-M3):

```bash
# Compile and launch the multi-tasking demo on QEMU Cortex-M3
make qemu

# Run all 27 automated kernel verification tests inside QEMU
make qemu-test
```
*(Press `Ctrl+C` to stop the demo execution)*

---

## Included Demo Application

The demo app is an embedded sensor monitoring pipeline demonstrating multi-task coordination:

1. **Heartbeat Task (Priority: Low / 1)**:
   - Toggles a virtual LED every 500 ms to indicate system liveness.
2. **Sensor Producer Task (Priority: Normal / 3)**:
   - Samples simulated analog temperature, humidity, and battery voltage every 250 ms.
   - Packages the reading into a `telemetry_packet_t` and pushes it into `g_telemetry_queue`.
3. **Data Processor Task (Priority: High / 5)**:
   - Waits on `g_telemetry_queue` with a 1000 ms timeout.
   - Computes a rolling average temperature and checks threshold limits.
   - Triggers the **ALARM LED** if temperature exceeds 28.0°C.
   - Safely updates shared statistics under `g_stats_mutex`.
4. **System Monitor Task (Priority: Low / 1)**:
   - Wakes every 2000 ms, acquires `g_stats_mutex`, and prints runtime telemetry metrics.

---

## API Reference

### System & Timing
```c
rtos_status_t rtos_init(void);
void          rtos_start(void);
uint32_t      rtos_get_tick_count(void);
uint32_t      rtos_ms_to_ticks(uint32_t ms);
uint32_t      rtos_ticks_to_ms(uint32_t ticks);
void          rtos_yield(void);
```

### Task Management
```c
rtos_status_t rtos_task_create(rtos_task_t *out_task,
                              const char *name,
                              rtos_task_func_t func,
                              void *arg,
                              uint8_t priority,
                              uint32_t stack_size);

void          rtos_task_delete(rtos_task_t task);
void          rtos_task_suspend(rtos_task_t task);
void          rtos_task_resume(rtos_task_t task);
void          rtos_delay_ms(uint32_t ms);
void          rtos_delay_ticks(uint32_t ticks);
rtos_task_t   rtos_task_get_current(void);
```

### Message Queues
```c
rtos_status_t rtos_queue_create(rtos_queue_t *out_queue, uint32_t capacity, uint32_t item_size);
void          rtos_queue_delete(rtos_queue_t queue);
rtos_status_t rtos_queue_send(rtos_queue_t queue, const void *item, uint32_t timeout_ms);
rtos_status_t rtos_queue_receive(rtos_queue_t queue, void *out_item, uint32_t timeout_ms);
uint32_t      rtos_queue_count(rtos_queue_t queue);
uint32_t      rtos_queue_spaces(rtos_queue_t queue);
```

### Mutexes & Semaphores
```c
rtos_status_t rtos_mutex_create(rtos_mutex_t *out_mutex);
rtos_status_t rtos_mutex_lock(rtos_mutex_t mutex, uint32_t timeout_ms);
rtos_status_t rtos_mutex_unlock(rtos_mutex_t mutex);
void          rtos_mutex_delete(rtos_mutex_t mutex);

rtos_status_t rtos_sem_create(rtos_sem_t *out_sem, uint32_t max_count, uint32_t initial_count);
rtos_status_t rtos_sem_wait(rtos_sem_t sem, uint32_t timeout_ms);
rtos_status_t rtos_sem_signal(rtos_sem_t sem);
void          rtos_sem_delete(rtos_sem_t sem);
```

---

## Configuration (`include/rtos_config.h`)

Tune kernel behavior to match your system constraints:

| Macro | Default | Description |
|---|---|---|
| `RTOS_CONFIG_TICK_RATE_HZ` | `100` | Kernel tick frequency (100 Hz = 10 ms per tick) |
| `RTOS_CONFIG_MAX_PRIORITIES` | `8` | Number of priority levels (0 lowest, 7 highest) |
| `RTOS_CONFIG_MAX_TASKS` | `16` | Maximum concurrent active tasks |
| `RTOS_CONFIG_TIME_SLICING` | `1` | Enable round-robin cycling for equal priorities |
| `RTOS_CONFIG_MAX_QUEUES` | `16` | Static memory allocation limit for queues |
| `RTOS_CONFIG_MAX_MUTEXES` | `16` | Static memory allocation limit for mutexes |

---

## Hardware Porting Guide

To port NovaRTOS to your target microcontroller (e.g. STM32, NXP, RP2040):
1. Review the port interface contract in [`kernel/include/port.h`](kernel/include/port.h).
2. Reference the ARM Cortex-M implementation in [`kernel/port/cortex_m/port_cm.c`](kernel/port/cortex_m/port_cm.c).
3. Connect your chip's timer interrupt to `SysTick_Handler()` (calling `kernel_tick_step()`).
4. Trigger context switching via PendSV or software trap in `port_switch_context()`.
