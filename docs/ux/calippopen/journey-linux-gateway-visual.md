# Journey Map — Linux Systems Engineer
## "Build a CANopen FD gateway / master node with async C++20"

**Epic**: calippopen | **Jobs served**: J2 (primary), J3 (secondary)
**Persona**: Linux systems engineer
**Date**: 2026-02-28

---

## Journey Stages

| # | Stage | Action | System Response | Emotion | Confidence |
|---|-------|--------|-----------------|---------|:----------:|
| 1 | **Include SocketCAN driver** | Add `#include <calippopen/drivers/socketcan_fd.hpp>`, open socket | `SocketCanFdDriver` satisfies `CanDriver` concept; opens SocketCAN FD socket in one call | Curious — "this is just one include?" | 3/5 |
| 2 | **Reuse MCU OD** | Include shared `od/device_od.hpp` from the MCU project | Same constexpr OD compiles on Linux; SDO client gets typed access to all entries | Surprised — "the MCU OD just works here, no translation layer" | 4/5 |
| 3 | **Configure as master / NMT commander** | Instantiate `NmtCommander<OD, CanDriver>` | NMT commander can send Start, Stop, Reset to all nodes or specific Node-IDs | Settled — "the role is explicit in the type" | 4/5 |
| 4 | **Issue async SDO transfers** | `co_await node.sdo_upload<OD::Index::DeviceType>(node_id)` | Coroutine suspends until SDO response received; resumes with typed result | Delight — "coroutine SDO — I was not expecting this" | 5/5 |
| 5 | **Subscribe to PDO events** | `node.on_rpdo<OD::Index::StatusWord>([](auto val){ ... })` | RPDO subscription is typed to OD entry; lambda receives correct `uint16_t`, not raw bytes | Satisfaction — "no manual byte extraction" | 5/5 |
| 6 | **Run CI on vcan** | `cmake --build . --target linux_integration_test` | Tests run against vcan0; simulated device node (calippopen slave) responds to master | Confidence — "my gateway logic is tested in CI without hardware" | 5/5 |
| 7 | **Deploy against real bus** | Launch daemon on production Linux with physical SocketCAN hardware | FD frames exchanged at configured data rate; gateway bridges CANopen to upstream service | Calm — "vcan tests predicted real behavior accurately" | 5/5 |

---

## Emotional Arc

```
Confidence
    │
  5 │                         ★ (4) Coroutine SDO  ★ (5) Typed RPDO  ★ (6,7)
    │
  4 │              ●──────●
    │
  3 │    ●
    │
  2 │
    │
  1 │
    └──────────────────────────────────────────────────────
       (1)  (2)  (3)  (4)  (5)  (6)  (7)
      Sock  OD  NMT  SDO  PDO   CI  Prod
```

---

## Key Developer Experience Moments

### Moment of Truth #1 — Typed SDO (Step 4)
Traditional approach:
```cpp
// Old: raw bytes, manual timeout, callback
sdo_read(node_id, 0x1000, 0x00, buf, 4, timeout_ms, sdo_done_cb);
```
calippopen approach:
```cpp
// New: typed, awaitable, compiler-checked
uint32_t device_type = co_await node.sdo_upload<OD::Index::DeviceType>(node_id);
```
**Expected feeling**: "This is what I wanted SDO to feel like for the past 5 years."

### Moment of Truth #2 — Typed RPDO (Step 5)
```cpp
node.on_rpdo<OD::Index::StatusWord>(node_id, [](uint16_t status) {
    if (status & StatusWord::Fault) handle_fault();
});
```
No byte offset arithmetic. No cast. The type comes from the OD definition.
**Expected feeling**: "I trust this. I don't trust raw byte offsets."

### Moment of Truth #3 — CAN FD transparent (Step 1 / Step 7)
Developer passes FD payload (36 bytes) in an SDO segment. The stack handles bit-rate switch automatically. No special path for FD vs. classical.

**Expected feeling**: "FD is just... there. I didn't have to do anything special."

---

## Async Model

calippopen's Linux async API is designed around the **executor + awaitable** model:

| Use case | API shape |
|----------|-----------|
| SDO upload | `co_await node.sdo_upload<Index>(node_id)` → typed value |
| SDO download | `co_await node.sdo_download<Index>(node_id, value)` |
| NMT command | `node.nmt_start(node_id)` (fire-and-forget or awaitable) |
| PDO receive | `node.on_rpdo<Index>(node_id, callback)` |
| PDO transmit | `node.tpdo_trigger<Index>()` |
| Node heartbeat monitor | `co_await node.wait_heartbeat(node_id, timeout)` |

The executor is injected; calippopen does not mandate a specific runtime. It works with:
- Asio `io_context`
- `std::execution` schedulers (P2300 / C++26)
- Any custom executor satisfying the `Executor` concept

---

## Error Paths

| Step | Failure | Response |
|------|---------|----------|
| 1 | Physical CAN interface not FD-capable | `SocketCanFdDriver::open()` returns `std::unexpected("Interface does not support CAN FD")` |
| 4 | SDO timeout (remote node not responding) | `co_await` throws `SdoTimeoutError`; node_id and index logged |
| 4 | SDO abort code received | `co_await` throws `SdoAbortError` with CiA 301 abort code and human-readable description |
| 5 | RPDO mapping mismatch (remote node maps different bytes) | Warning logged; payload bytes received but type-safe decode skipped |
| 6 | vcan0 not up in CI | CI step fails with clear remediation in GitHub Actions log |

---

## Definition of Done

- [ ] `SocketCanFdDriver` opens CAN FD socket; concept check passes
- [ ] Shared OD header used without modification from MCU project
- [ ] Async SDO upload/download tested with real response and timeout paths
- [ ] Typed RPDO subscription receiving correct values from vcan test slave
- [ ] NMT commander can start/stop/reset nodes
- [ ] Integration tests pass on vcan in CI pipeline
- [ ] No thread-safety bugs under concurrent SDO + PDO traffic (tested with TSan)
