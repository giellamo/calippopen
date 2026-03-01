# Journey Map — MCU Firmware Engineer
## "Implement a production CANopen FD device node on a new MCU target"

**Epic**: calippopen | **Jobs served**: J1 (primary), J3 (secondary)
**Persona**: Firmware / embedded engineer
**Date**: 2026-02-28

---

## Journey Stages

| # | Stage | Action | System Response | Emotion | Confidence |
|---|-------|--------|-----------------|---------|:----------:|
| 1 | **Port CAN driver** | Implement `CanDriver` concept for target peripheral (e.g., STM32 FDCAN) | Concept check validates API surface at compile time; missing methods named explicitly | Curious — "will this concept check catch my mistakes?" | 3/5 |
| 2 | **Define OD** | Declare device Object Dictionary as `constexpr` struct in `od/device_od.hpp` | Compiler validates types, index ranges, and attribute flags at build time | Confidence growing — "first time OD misconfiguration was a compile error, not a runtime bug" | 4/5 |
| 3 | **Configure NMT** | Instantiate `NmtStateMachine<OD>` with initial state and allowed transitions | State machine initialized from OD data; illegal transitions are compile-time violations | Calm — "the state machine is just types" | 4/5 |
| 4 | **Map PDOs** | Define TPDO and RPDO mappings in OD at compile time | PDO engine validates mapping consistency against OD entries | Satisfied — "mapping validated before flash" | 4/5 |
| 5 | **Implement SDO server** | Attach `SdoServer<OD, CanDriver>` to the node | SDO server handles upload/download for all OD entries automatically | Mild relief — "expedited and segmented handled by the stack" | 4/5 |
| 6 | **Test on Linux vcan** | Build Linux target with the same OD, run SDO/PDO smoke tests via vcan | vcan-based tests exercise full protocol path; same binary logic as MCU | Delight — "I just tested my firmware on Linux before touching the board" | 5/5 |
| 7 | **Flash and validate** | Flash MCU binary, attach a CANopen master (or calippopen master on Linux) | Device responds to NMT Start, enters Operational, sends TPDOs | Satisfaction — "it just worked on the first flash" | 5/5 |

---

## Emotional Arc

```
Confidence
    │
  5 │                              ★ (6) Tests pass on vcan  ★ (7) First flash works
    │
  4 │              ●──────────────────────●
    │         ●
  3 │    ●
    │
  2 │
    │
  1 │
    └──────────────────────────────────────────────────────
       (1)  (2)  (3)  (4)  (5)  (6)  (7)
      Port  OD  NMT  PDO  SDO  vcan Flash
```

---

## Key Developer Experience Moments

### Moment of Truth #1 — First Concept Check (Step 1)
The developer forgets to implement `send(CanFdFrame const&)` on their driver. Instead of a runtime crash at the first frame, they see:

```
error: concept 'calippopen::CanDriver<StmFdcanDriver>' not satisfied
note: missing method 'send(calippopen::CanFdFrame const&)'
```
**Expected feeling**: "Oh! That's exactly what I missed. Fixed in 30 seconds."

### Moment of Truth #2 — First OD Error (Step 2)
Developer sets Heartbeat period to `0xFFFF0000` (too large for `uint16_t`):
```
static_assert failed: OD[0x1017] sub0 value exceeds uint16_t range
```
**Expected feeling**: "I'd have found this only after flashing before. This is better."

### Moment of Truth #3 — Linux Simulation (Step 6)
Developer runs `./linux_node --vcan vcan0` and opens candump. TPDOs arrive at the mapped interval, SDO upload returns the correct value. No hardware involved.

**Expected feeling**: "I just validated 80% of the firmware on my laptop. Huge."

---

## Error Paths

| Step | Failure | Response |
|------|---------|----------|
| 1 | Target compiler (arm-gcc 11) missing C++20 `<concepts>` | Static error with minimum compiler version guidance |
| 2 | Index conflict in OD (two entries at same index/subindex) | `static_assert` names both conflicting entries |
| 4 | PDO mapped to OD entry with incompatible access type (WO mapped to TPDO) | Compile-time error: "TPDO mapping requires readable OD entry" |
| 6 | Node-ID conflict on vcan (two nodes with same ID) | Runtime warning: "Duplicate Node-ID 1 detected on bus" |
| 7 | MCU CAN peripheral not initialized before calippopen tick | `assert()` or concept-enforced precondition; guidance in error message |

---

## Definition of Done

- [ ] `CanDriver` concept implemented for target peripheral and passing concept check
- [ ] OD fully defined in `od/device_od.hpp`; zero runtime OD init calls
- [ ] NMT state machine transitions verified on vcan smoke test
- [ ] At least one TPDO and one RPDO exercised in vcan tests
- [ ] SDO upload and download tested via vcan
- [ ] MCU binary links with zero heap allocation
- [ ] Protocol tests pass on Linux before hardware flash
