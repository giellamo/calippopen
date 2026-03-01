# Journey Map — Walking Skeleton (Feature 0)
## "Get one Heartbeat frame to transfer on both Linux and MCU from the same codebase"

**Epic**: calippopen | **Jobs served**: J1 (partial), J3 (core validation)
**Persona**: Any developer starting a new calippopen-based project
**Date**: 2026-02-28

---

## Journey Overview

```
[Start] New project, calippopen added as dep
         ↓
[1] Configure CMake / build system
         ↓
[2] Define minimal OD in shared header
         ↓
[3] Implement CanDriver concept (Linux/vcan)
         ↓
[4] Implement CanDriver concept (MCU stub)
         ↓
[5] Write heartbeat sender (shared logic)
         ↓
[6] Run on Linux vcan — verify frame received
         ↓
[7] Cross-compile for MCU — verify it links
         ↓
[End] Skeleton validated — same binary logic on both targets
```

---

## Detailed Journey Table

| # | Stage | Actor Action | System Response | Expected Output | Shared Artifact |
|---|-------|-------------|-----------------|-----------------|-----------------|
| 1 | **Bootstrap** | Add `calippopen` via CMake `FetchContent` | CMake resolves headers, sets compile options (-std=c++20, freestanding mode for MCU) | Project compiles with empty main | `CMakeLists.txt` |
| 2 | **OD Definition** | Create `od/device_od.hpp` with `constexpr` OD (Device Type + Heartbeat Producer entry) | Compiler validates OD at build time via C++20 concepts | Compile-time error if OD is malformed | `od/device_od.hpp` ← **single source of truth** |
| 3 | **Linux Driver** | Implement `VcanDriver` satisfying `CanDriver<VcanDriver>` concept | Concept check passes at compile time | `VcanDriver` opens vcan0, sends/receives raw CAN FD frames | `drivers/vcan_driver.hpp` |
| 4 | **MCU Driver stub** | Implement `McuCanDriver` stub satisfying `CanDriver` concept | Concept check passes for arm-gcc target | MCU target links; stub logs frame instead of sending | `drivers/mcu_can_driver.hpp` |
| 5 | **Shared logic** | Instantiate `HeartbeatProducer<DeviceOd, CanDriver>` from shared headers | Protocol state machine initialized from OD constexpr data | Single `HeartbeatProducer` type, same on Linux and MCU | `protocol/heartbeat_producer.hpp` |
| 6 | **Linux smoke test** | Run Linux binary against vcan0 with a candump listener | calippopen sends Heartbeat frame (0x700 + Node-ID) at 1 Hz | Frame visible in candump output; test asserts frame ID and payload | test output / vcan |
| 7 | **MCU cross-compile** | `cmake --build . --target mcu` with arm-none-eabi-g++ | Same shared headers compile for freestanding target | MCU binary links with zero heap allocation; no std::cout or filesystem | MCU ELF binary |

---

## Emotional Arc

```
Confidence
    │
  5 │                              ★ (6) Frame received on vcan!
    │                         ●
  4 │                    ●
    │               ●
  3 │          ●
    │     ●
  2 │●
    │
  1 │
    └──────────────────────────────────────────────────────
       (1)  (2)  (3)  (4)  (5)  (6)  (7)
      Boot  OD  Vcn  MCU  Shr  Run  Xcp
```

| Step | Emotion | Reason |
|------|---------|--------|
| 1 — Bootstrap | Cautious | "Will CMake work out of the box?" |
| 2 — OD Definition | Curious | "Interesting — the OD is a constexpr struct, not a C table" |
| 3 — Linux Driver | Growing confidence | "Concept check caught my typo at compile time" |
| 4 — MCU stub | Mild anxiety | "Will arm-gcc accept C++20 headers?" |
| 5 — Shared logic | Relief | "Same file included by both targets — no ifdefs" |
| 6 — Linux run | Delight | "Frame in candump — it works!" |
| 7 — Cross-compile | Satisfaction | "MCU binary links. Skeleton validated." |

---

## Error Paths

| Step | Failure Mode | Expected Behavior |
|------|-------------|-------------------|
| 1 | CMake version < 3.28 (no C++20 freestanding) | Clear error message with minimum version requirement |
| 2 | OD entry with wrong type (e.g., `uint8_t` for a `uint32_t` index) | `static_assert` with readable message pointing to entry |
| 3 | `VcanDriver` missing a required concept method | Compiler error names the missing method and concept |
| 4 | MCU stdlib feature used in shared header | Compile error on freestanding target; header must use `<cstdint>` only |
| 6 | vcan0 interface not up | Runtime error: "vcan0 not found — run `sudo modprobe vcan && sudo ip link add vcan0 type vcan && sudo ip link set vcan0 up`" |

---

## Definition of Done

- [ ] `cmake --build . --target linux_test` passes (Heartbeat frame received on vcan)
- [ ] `cmake --build . --target mcu` succeeds with arm-none-eabi-g++ 12+
- [ ] No heap allocation in MCU binary (verified by linker map or AddressSanitizer stub)
- [ ] `od/device_od.hpp` included by both targets without `#ifdef` guards
- [ ] Zero warnings on `-Wall -Wextra -Werror` for both targets
