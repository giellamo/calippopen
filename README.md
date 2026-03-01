# calippopen

![calippopen](calippopen.png)

A C++20 CANopen FD protocol stack targeting both **Linux** (SocketCAN, async gateways) and **MCUs** (arm-none-eabi, freestanding, zero heap).

## Key Properties

- **Zero allocation** on MCU targets — verified via linker map in CI
- **Compile-time Object Dictionary** — OD shape is a C++ type, not a runtime table
- **Single shared header** between MCU and Linux — no `#ifdef` platform guards
- **FP-style pure core** — protocol functions are pure transforms; `Node<OD, Driver>` is the only effect executor
- **C++20 concepts** as ports — `CanDriver` and `Executor` are concepts, not abstract base classes

## Architecture

```
calippopen::vcan       (test/CI, Linux-only)
    ↓
calippopen::linux      (SocketCAN, async, coroutines)
    ↓
calippopen::core       (freestanding, zero deps — shared with MCU)
    ↑
od/device_od.hpp       (user's Object Dictionary)
McuCanDriver           (user's MCU driver — satisfies CanDriver concept)
```

## Build

All builds and tests run inside the Ubuntu 24.04 Docker container:

```bash
# First time (host, once per boot)
sudo modprobe vcan

# Build and test
docker compose run --rm ci
```

Individual targets:

```bash
docker compose run --rm build-linux     # Linux g++-14
docker compose run --rm build-mcu       # arm-none-eabi cross-compile
docker compose run --rm test-unit       # unit tests
docker compose run --rm test-integration # vcan integration tests
```

## Standards

- ISO/IEC 14882:2020 (C++20), `-std=c++20`
- CiA 301 CANopen FD application layer
- ISO 11898-1:2015 CAN FD physical layer
