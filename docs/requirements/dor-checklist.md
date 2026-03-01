# Definition of Ready Checklist — calippopen

**Epic**: calippopen — CANopen FD stack in C++20 (Linux + MCU)
**Date**: 2026-02-28
**Wave**: DISCUSS → DESIGN handoff gate
**Reviewer**: Luna (nw-product-owner)

> A feature passes the Definition of Ready when all 8 items below are validated with evidence.
> Items marked ❌ are blockers; items marked ⚠️ are known gaps to address in DESIGN.

---

## DoR Checklist

### 1. Clear Problem Statement ✅

**Criterion**: The problem the feature solves is stated unambiguously, with the persona affected and the current pain.

**Evidence**:
- JTBD Four Forces documented in `docs/ux/calippopen/jtbd-four-forces.md`
- J1 (MCU): No production C++20 zero-allocation CANopen stack exists
- J2 (Linux): No async C++ CANopen FD stack for Linux
- J3 (Cross-target): All existing stacks have separate MCU and Linux ODs → divergence bugs
- Satisfaction scores: J1=1/10, J2=2/10, J3=1/10 (near zero) → validated high opportunity

**Status**: ✅ PASS

---

### 2. User Stories Written and Traced ✅

**Criterion**: All user stories are written in As/I want/So that format. Every story traces to at least one JTBD job.

**Evidence**: `docs/requirements/user-stories.md`
- 19 stories written across 8 epics
- Every story has `Job trace: J1`, `J2`, or `J3` annotation
- Story map summary table shows complete coverage

**Status**: ✅ PASS

---

### 3. Acceptance Criteria Testable ✅

**Criterion**: Every user story has at least one Given-When-Then acceptance criterion that can be automated.

**Evidence**: `docs/requirements/acceptance-criteria.md`
- 38 acceptance criteria written
- All in Given-When-Then format
- All reference observable outputs (compiler errors, CAN frames, return values, linker map symbols)
- Gherkin feature files also available in `docs/ux/calippopen/*.feature`

**Status**: ✅ PASS

---

### 4. Scope Bounded ✅

**Criterion**: Out-of-scope items are explicitly listed to prevent scope creep.

**Evidence**: `docs/requirements/requirements.md` — "Out of Scope (v1)" section
- SDO Block Transfer: deferred
- SYNC protocol: deferred
- EMCY protocol: deferred
- LSS: deferred
- CANopen Safety (CiA 304): deferred
- DS402 profile: deferred
- GUI / EDS generator: deferred

**Status**: ✅ PASS

---

### 5. Dependencies Identified ✅

**Criterion**: External dependencies (tools, libraries, standards) are listed with their availability confirmed.

**Evidence**:
| Dependency | Type | Available |
|------------|------|-----------|
| C++20 compiler: arm-none-eabi-g++ 12+ | Toolchain | ✅ Available (GCC ARM 12 released 2022) |
| C++20 compiler: g++ 12+ / clang 14+ | Toolchain | ✅ Available on Ubuntu 22.04+ |
| CMake 3.28+ | Build system | ✅ Available |
| Linux SocketCAN (CAN FD) | OS feature | ✅ Kernel 3.6+ for CAN FD |
| vcan kernel module | OS feature | ✅ modprobe vcan |
| CiA 301 v4.2 standard | Protocol spec | ✅ Publicly available |
| No external C++ library dependencies | — | ✅ Intentional design choice |

**Status**: ✅ PASS

---

### 6. Non-Functional Requirements Specified ✅

**Criterion**: At least performance, reliability, and constraints requirements are stated.

**Evidence**: `docs/requirements/requirements.md` — NFR section
- NFR-01: Zero heap allocation on MCU
- NFR-02: Compiler compatibility matrix
- NFR-03: Freestanding C++20 compliance
- NFR-04: CiA 301 compliance
- NFR-05: Thread safety on Linux (TSan verified)
- NFR-06: Test coverage targets
- NFR-07: No external runtime dependencies

**Status**: ✅ PASS

---

### 7. Walking Skeleton Defined ✅

**Criterion**: For greenfield projects, a thin end-to-end slice is defined that validates the riskiest assumption.

**Evidence**:
- Journey map: `docs/ux/calippopen/journey-walking-skeleton-visual.md`
- YAML schema: `docs/ux/calippopen/journey-walking-skeleton.yaml`
- Gherkin: `docs/ux/calippopen/journey-walking-skeleton.feature`
- User stories: US-01, US-02 (Epic 0)
- Riskiest assumption validated by skeleton: **J3 — same OD header compiles on MCU and Linux without #ifdef**

**Status**: ✅ PASS

---

### 8. Handoff Artifacts Complete ✅

**Criterion**: All required DISCUSS wave artifacts are present and internally consistent.

**Evidence**:

| Artifact | Path | Status |
|----------|------|--------|
| Job Stories | `docs/ux/calippopen/jtbd-job-stories.md` | ✅ |
| Four Forces | `docs/ux/calippopen/jtbd-four-forces.md` | ✅ |
| Opportunity Scores | `docs/ux/calippopen/jtbd-opportunity-scores.md` | ✅ |
| Walking Skeleton Visual | `docs/ux/calippopen/journey-walking-skeleton-visual.md` | ✅ |
| Walking Skeleton YAML | `docs/ux/calippopen/journey-walking-skeleton.yaml` | ✅ |
| Walking Skeleton Gherkin | `docs/ux/calippopen/journey-walking-skeleton.feature` | ✅ |
| MCU Integration Journey Visual | `docs/ux/calippopen/journey-mcu-integration-visual.md` | ✅ |
| MCU Integration Gherkin | `docs/ux/calippopen/journey-mcu-integration.feature` | ✅ |
| Linux Gateway Journey Visual | `docs/ux/calippopen/journey-linux-gateway-visual.md` | ✅ |
| Linux Gateway Gherkin | `docs/ux/calippopen/journey-linux-gateway.feature` | ✅ |
| Shared Artifacts Registry | `docs/ux/calippopen/shared-artifacts-registry.md` | ✅ |
| Requirements | `docs/requirements/requirements.md` | ✅ |
| User Stories | `docs/requirements/user-stories.md` | ✅ |
| Acceptance Criteria | `docs/requirements/acceptance-criteria.md` | ✅ |
| DoR Checklist | `docs/requirements/dor-checklist.md` | ✅ (this document) |

**Status**: ✅ PASS

---

## DoR Summary

| # | Item | Status |
|---|------|:------:|
| 1 | Clear problem statement | ✅ |
| 2 | User stories written and traced | ✅ |
| 3 | Acceptance criteria testable | ✅ |
| 4 | Scope bounded | ✅ |
| 5 | Dependencies identified | ✅ |
| 6 | Non-functional requirements specified | ✅ |
| 7 | Walking skeleton defined | ✅ |
| 8 | Handoff artifacts complete | ✅ |

**RESULT: 8/8 — ✅ READY FOR DESIGN WAVE**

---

## Recommended Next Wave

**Command**: `/nw:design calippopen`

**Key inputs for the architect**:
1. Walking Skeleton (US-01, US-02) is the highest priority — validate J3 (cross-target parity) immediately
2. `CanDriver` concept is the central abstraction — architecture should flow from it
3. Freestanding C++20 constraint eliminates the hosted standard library from the core — architect must confirm which `<std*>` headers are safe in freestanding mode for the target compilers
4. Async executor model for the Linux API needs an architecture decision: Asio vs. P2300 vs. custom executor concept
5. OD DSL design is the riskiest C++ implementation challenge — architect should prototype it early
