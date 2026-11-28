# Producer-Consumer System

## Overview
This project implements the classic Producer-Consumer model in C++ using POSIX shared memory and semaphores.

The system contains:
- **Producers:** Each producer generates random price updates for one commodity and writes them to a shared buffer.
- **Consumer:** Reads the updates from the buffer, updates the commodity's current price and average of the latest five readings, and displays the results in a terminal dashboard.

## How It Works
1. The consumer and producers open the same shared-memory region.
2. A producer generates a price using the specified mean and standard deviation.
3. The producer waits until the buffer has an empty slot, then locks the mutex and inserts the price.
4. The producer releases the mutex and signals that the buffer contains a new entry.
5. The consumer waits for an available entry, locks the mutex, and removes it from the buffer.
6. The consumer releases the mutex, signals that a buffer slot is available, and updates the displayed price information.
7. Multiple producers can run at the same time, while semaphores protect the shared buffer from race conditions.

## Synchronization
The shared buffer uses three POSIX semaphores:
- **Mutex:** Allows only one process to access the buffer at a time.
- **Empty:** Counts the available buffer slots.
- **Full:** Counts the entries waiting to be consumed.

## Build
Compile the programs:
```bash
make
```

Remove the generated executables:
```bash
make clean
```

## Usage

Start the consumer:
```bash
./consumer <N>
```

Start a producer:
```bash
./producer <commodity> <mean> <stddev> <T> <N>
```

Example:
```bash
./consumer 40
./producer GOLD 1500 20 1000 40
```

Run multiple producers:
```bash
./producer GOLD 1500 20 1000 40 &
./producer SILVER 25 2 1200 40 &
./producer COPPER 150 8 1500 40 &
```

**Arguments:**
- `commodity`: Commodity name.
- `mean`: Mean of the generated price distribution.
- `stddev`: Standard deviation of the distribution.
- `T`: Time between price updates, in milliseconds.
- `N`: Shared buffer capacity.

**Important:** The consumer and all producers must use the same buffer capacity `N`.
