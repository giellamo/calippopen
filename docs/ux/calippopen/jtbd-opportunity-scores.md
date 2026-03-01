# JTBD Opportunity Scores — calippopen

**Epic**: calippopen — CANopen FD stack in C++20 (Linux + MCU)
**Date**: 2026-02-28
**Wave**: DISCUSS

> **Opportunity Score** = Importance + max(Importance − Current Satisfaction, 0)
> Scores ≥ 15 are high-priority opportunities. Range: 0–20.

---

## Scoring Table

| Job | Description | Importance (1–10) | Satisfaction (1–10) | Opportunity Score | Priority |
|-----|-------------|:-----------------:|:-------------------:|:-----------------:|:--------:|
| **J1** | MCU: zero-alloc C++20 CANopen FD node | 9 | 1 | **17** | 🔴 Critical |
| **J2** | Linux: async C++20 FD gateway / master | 8 | 2 | **14** | 🟠 High |
| **J3** | Cross-target: shared OD + protocol logic | 8 | 1 | **15** | 🔴 Critical |

---

## Rationale

### J1 — Score 17 (Critical)
- **Importance 9**: Every CANopen MCU implementation needs this. Safety-critical markets (CiA 417, CANopen FD lift/elevator) actively demand zero-allocation stacks.
- **Satisfaction 1**: No production-ready C++20 CANopen stack for MCUs exists as of 2026. CANopenNode is C99. Lely is C++11 with heavy runtime allocation. Score reflects near-zero market satisfaction.
- **Gap = 8** → top opportunity.

### J3 — Score 15 (Critical)
- **Importance 8**: Cross-target parity eliminates an entire class of integration bugs. CI testability on Linux dramatically accelerates development.
- **Satisfaction 1**: No known CANopen stack offers this today. All existing stacks are either MCU-only or Linux-only with separate OD definitions.
- **Gap = 7** → second-highest opportunity; strongly differentiates calippopen.

### J2 — Score 14 (High)
- **Importance 8**: Linux-side tools are needed in every CANopen product for commissioning, diagnostics, and testing.
- **Satisfaction 2**: python-can + canopen exists and is widely used, partially satisfying the need — but it is Python, not C++, and it does not share types with the MCU stack.
- **Gap = 6** → strong opportunity, especially for teams already committed to a C++ codebase.

---

## Strategic Implications

1. **J1 and J3 are the core differentiators** — build these first and build them well.
2. **J2 derives value from J3**: the Linux async API is most compelling when it shares OD types with the MCU build. J2 without J3 is just another SocketCAN wrapper.
3. **CAN FD** is a hard requirement across all three jobs — it must be a first-class design constraint from day one, not an afterthought.
4. **Walking Skeleton priority**: the skeleton must validate J3 (same headers compile on both targets) as its first deliverable — this is the riskiest assumption to validate early.
