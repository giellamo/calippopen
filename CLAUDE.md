# CLAUDE.md — calippopen Development Guide

This file is read by AI development agents (Claude Code, nWave agents) at the start of every session. It defines the non-negotiable rules of this codebase.

---

## Project

**calippopen** — C++20 CANopen FD protocol stack
**Location**: `/home/giellamo/projects/calippopen`
**Standard**: ISO/IEC 14882:2020 (`-std=c++20`)
**Targets**: Linux (g++ 12+ / clang 14+) and MCU (arm-none-eabi-g++ 12+, freestanding)

---

## Development Paradigm: FP-Style Pure Core / Effect Shell

This is the most important rule in this file. All protocol logic follows the FP-style pure-core / effect-shell pattern. See `docs/adrs/ADR-004-paradigm-fp-pure-core.md`.

### The Pattern in One Sentence

Protocol functions take state and input, return new state and effect descriptors. They do not perform I/O. `Node<OD, Driver>` performs the effects.

### Rules

1. **No side effects in protocol functions.** `nmt::process()`, `sdo::handle_download()`, `pdo::map_tpdo()`, `heartbeat::make_heartbeat_frame()` must not call `Driver::send()`, write to OD storage, or call any I/O. They return values describing what should happen.

2. **State is a value type.** `NmtState`, `SdoState` are values, not objects with identity. Protocol functions take state by value (or const reference) and return new state. They do not mutate their arguments.

3. **No virtual dispatch in calippopen::core.** No `virtual` functions, no `virtual` destructors, no `dynamic_cast`, no `typeid`. Polymorphism is achieved via template parameters and C++20 concepts.

4. **Concepts are ports.** `CanDriver` and `Executor` are C++20 concept definitions. They define the API surface that adapters must satisfy. They are not abstract base classes.

5. **`Node<OD, Driver>` is the only place where effects are realized.** `Node::on_tick()` and `Node::on_frame_received()` are the only methods that call `Driver::send()` or write to `OdStorage`.

6. **No heap in protocol logic.** No `new`, `delete`, `malloc`, `std::make_shared`, `std::vector`, `std::string` in any file under `include/calippopen/` (core) or in MCU-target code.

---

## Architecture Layers

```
calippopen::vcan       (test/CI, linux-only)
    ↓ depends on
calippopen::linux      (hosted, Linux-only: SocketCAN, async, coroutines)
    ↓ depends on
calippopen::core       (freestanding, shared, zero deps)
    ↑ depends on (user provides)
od/device_od.hpp       (user's Object Dictionary — uses OD DSL types)
McuCanDriver           (user's MCU driver — satisfies CanDriver concept)
```

Dependencies ONLY flow inward toward calippopen::core. Core never depends on linux or vcan.

---

## Freestanding Header Rules

Any file under `include/calippopen/` (except `include/calippopen/linux/` and `include/calippopen/vcan/`) MUST compile on arm-none-eabi-g++ 12 with `-ffreestanding -fno-exceptions -fno-rtti`.

**Permitted in core headers** (verified — see ADR-003):
`<cstdint>`, `<cstddef>`, `<type_traits>`, `<concepts>`, `<array>`, `<span>`, `<optional>`, `<expected>`, `<utility>`, `<limits>`, `<compare>`, `<cstring>`, `<climits>`, `<bit>`

**Never permitted in core headers**:
`<iostream>`, `<fstream>`, `<string>`, `<vector>`, `<map>`, `<thread>`, `<mutex>`, `<memory>`, `<exception>`, `<stdexcept>`, `<chrono>`, `<format>`, `<coroutine>`, `<functional>` (only `std::invoke` subset permitted), `<atomic>`

**Enforcement**: The MCU CMake target (`cmake --build . --target mcu`) compiles core headers with `-ffreestanding`. A violation is a build error. This is not optional.

---

## OD DSL Rules

The OD is a C++ type, not a runtime object. See `docs/adrs/ADR-002-od-dsl-design.md`.

- OD entries: `OdEntry<Index, SubIndex, Type, Access, Default>`
- OD map: `OdMap<Entry1, Entry2, ...>` — type-level parameter pack
- Duplicate (index, subindex) pairs: compile-time `static_assert` — never a runtime check
- Writable OD values: stored as value-typed fields in `OdStorage<OD>` inside `Node`, not in a runtime map
- User's `od/device_od.hpp` is the single source of truth — same file included on both MCU and Linux builds

---

## Error Handling Rules

- **calippopen::core**: All errors via `std::expected<T, E>`. No exceptions thrown. No `abort()`.
- **calippopen::linux**: SDO timeout and SDO abort surface as exception types (`SdoTimeoutError`, `SdoAbortError`) at the coroutine awaitable boundary. Internal implementation still uses `std::expected`.
- **MCU drivers**: Return `std::expected<CanFdFrame, DriverError>` from `receive()`. Return `std::expected<void, DriverError>` from `send()` and `open()`.
- **Never use `std::terminate()`, `exit()`, or `abort()`** in protocol code. These are valid in driver stubs for unrecoverable hardware faults, not in protocol logic.
- **`std::optional` and `std::expected` with non-trivial types**: calippopen::core uses these types only with types satisfying `std::is_trivially_destructible_v<T>`. Enforce with `static_assert` at instantiation sites in `node.hpp` and protocol headers. A non-trivial `T` in `std::expected` on arm-none-eabi can pull in exception handling infrastructure.

---

## I/O and Formatting Rules

- **`calippopen::core`**: No I/O of any kind. Neither `<iostream>` nor `<format>` — both are hosted-only and forbidden by ADR-003. Protocol functions return values; they do not print.
- **`calippopen::linux`, `calippopen::vcan`, tests**: Use `<format>` / `std::format` for all text output. **Never include `<iostream>`** — no `std::cout`, `std::cerr`, `std::cin`.

```cpp
// BAD — never do this in this codebase
#include <iostream>
std::cerr << "error: " << msg << "\n";

// GOOD
#include <format>
std::fputs(std::format("error: {}\n", msg).c_str(), stderr);
// or, for structured output with a writer:
std::string text = std::format("node {:d} heartbeat timeout", node_id);
```

**CI invariant** (see Invariants section): `grep -r '#include.*iostream'` across the entire repo must return empty.

---

## Container Workflow

All builds and tests run inside the **Ubuntu 24.04 Docker image** defined in `Dockerfile`. Never build or test on the bare host.

### First-time setup (host, once per boot)
```bash
sudo modprobe vcan          # load vcan kernel module on the host
```

### Common commands
```bash
# Build the dev image (do this after Dockerfile changes)
docker compose build

# Linux build only
docker compose run --rm build-linux

# MCU cross-compile + zero-heap check
docker compose run --rm build-mcu

# Unit tests (no vcan needed)
docker compose run --rm test-unit

# Integration tests (vcan — requires modprobe on host first)
docker compose run --rm test-integration

# All tests
docker compose run --rm test-all

# Full CI gate (build linux + mcu + all guards + all tests)
docker compose run --rm ci
```

### vcan in the container
- The container runs with `--cap-add=NET_ADMIN` (not `--privileged`).
- The `vcan` kernel module must be loaded on the **host** (`sudo modprobe vcan`).
- The container creates the `vcan0` interface itself via `ip link add vcan0 type vcan`.
- `scripts/vcan-setup.sh` handles this and is called automatically by the devcontainer `postStartCommand`.

### CI (GitHub Actions)
- Runner: `ubuntu-24.04` (GitHub-hosted)
- `sudo modprobe vcan` runs on the runner before the container starts
- The container runs `ci` service logic and uploads JUnit XML results
- See `.github/workflows/ci.yml`

---

## Testing Rules

- **Unit tests** test pure protocol functions directly: pass state + input, assert on output. No driver stubs, no async machinery needed.
- **Integration tests** use VcanDriver on vcan0. Require `sudo modprobe vcan && sudo ip link add vcan0 type vcan && sudo ip link set vcan0 up`.
- **CI targets** (see technology-stack.md): `linux_test`, `mcu`, `linux_integration_test`, `ci`
- **MCU heap check**: after MCU build, a custom CMake post-build command greps the linker map for `malloc`, `sbrk`, `_malloc_av_`. Any match is a CI failure.
- **Thread safety**: `cmake --build . --target linux_test` with `-fsanitize=thread` must produce no races.

---

## File Layout

```
calippopen/
├── include/
│   └── calippopen/
│       ├── can_fd_frame.hpp       # core: CanFdFrame value type
│       ├── can_driver.hpp         # core: CanDriver concept (port)
│       ├── executor.hpp           # core: Executor concept (port)
│       ├── node.hpp               # core: Node<OD,Driver> composition root
│       ├── od/
│       │   ├── dsl.hpp            # core: OdEntry<>, OdMap<>, Access enum
│       │   └── query.hpp          # core: compile-time OD lookup helpers
│       ├── protocol/
│       │   ├── nmt.hpp            # core: NMT state machine (pure transform)
│       │   ├── sdo.hpp            # core: SDO encode/decode (pure)
│       │   ├── sdo_abort.hpp      # core: SdoAbortCode enum + descriptions
│       │   ├── pdo.hpp            # core: PDO map/unpack (pure)
│       │   └── heartbeat.hpp      # core: Heartbeat frame construction (pure)
│       ├── linux/
│       │   ├── socketcan_fd.hpp   # linux: SocketCanFdDriver
│       │   ├── async_node.hpp     # linux: AsyncNode<OD,Driver,Executor>
│       │   ├── sdo_client.hpp     # linux: co_await SDO awaitables
│       │   ├── nmt_commander.hpp  # linux: NMT command sender
│       │   └── adapters/
│       │       └── asio.hpp       # linux: Asio io_context → Executor adapter
│       └── vcan/
│           └── vcan_driver.hpp    # vcan: VcanDriver (test/CI only)
├── src/
│   └── linux/
│       ├── socketcan_fd.cpp       # linux: SocketCAN implementation
│       └── async_node.cpp         # linux: non-templated AsyncNode boilerplate
├── cmake/
│   ├── toolchain-linux.cmake      # Linux g++/clang toolchain
│   └── toolchain-arm-none-eabi.cmake  # MCU freestanding toolchain
├── tests/
│   ├── unit/                      # Pure function unit tests (Catch2)
│   └── integration/               # vcan integration tests (Catch2)
├── od/                            # NOT in repo — user provides this
│   └── device_od.hpp              # User's OD definition (OD DSL types)
├── CMakeLists.txt
└── CLAUDE.md                      # This file
```

---

## nWave Agent Roles

| Task | Agent |
|------|-------|
| Architecture decisions, component boundaries | `nw:solution-architect` (Morgan) |
| Acceptance criteria, Gherkin scenarios | `nw:acceptance-designer` |
| Implementation (writing headers, .cpp files, tests) | `nw:software-crafter` |
| Business requirements, user stories | `nw:business-analyst` |
| Code review, quality gate | `nw:code-reviewer` |

Do not ask `nw:software-crafter` to make architecture decisions. Do not ask `nw:solution-architect` to write implementation code. Bring ambiguous boundary questions to a `nw:solution-architect` session before implementing.

---

## Key ADRs (Decision Index)

| ADR | Decision | File |
|-----|----------|------|
| ADR-001 | Async: custom Executor concept, zero runtime deps | `docs/adrs/ADR-001-async-executor-model.md` |
| ADR-002 | OD DSL: template parameter pack of OdEntry types | `docs/adrs/ADR-002-od-dsl-design.md` |
| ADR-003 | Freestanding std header allowlist for arm-none-eabi-g++ 12 | `docs/adrs/ADR-003-freestanding-headers.md` |
| ADR-004 | Paradigm: FP-style pure-core / effect-shell | `docs/adrs/ADR-004-paradigm-fp-pure-core.md` |
| ADR-005 | Header-only core, compiled linux platform code | `docs/adrs/ADR-005-header-only-vs-compiled.md` |

When a new architectural decision is made, add a new ADR and update this table.

---

## Invariants (Never Violate)

These are hard invariants verified in CI. Violating them is a CI failure, not a code review comment.

1. `cmake --build . --target mcu` compiles with arm-none-eabi-g++ 12 — no exceptions
2. MCU linker map contains zero heap symbols (`malloc`, `sbrk`, `_malloc_av_`)
3. `grep -r '#ifdef\|#if defined' include/calippopen/` (excluding linux/ and vcan/) returns empty
4. `grep -r 'virtual ' include/calippopen/` returns empty
5. All protocol headers compile with `-ffreestanding -fno-exceptions -fno-rtti`
6. `grep -r '#include.*iostream' .` (excluding `build/` and `.git/`) returns empty — `<format>` is the only output mechanism in hosted layers
7. All builds and tests run inside the Ubuntu 24.04 container (`docker compose run --rm <service>`). The CI gate (`ci` service) is the authoritative pass/fail signal.
