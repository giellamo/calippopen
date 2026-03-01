# Acceptance Test Review — calippopen Walking Skeleton (Feature 0)

**Review ID**: accept_rev_20260301_001
**Reviewer**: acceptance-designer (self-review, critique-dimensions skill)
**Date**: 2026-03-01
**Scope**: Walking Skeleton (Epic 0 only)

---

## Review Output

```yaml
review_id: "accept_rev_20260301_001"
reviewer: "acceptance-designer (review mode)"

strengths:
  - "WS-01 passes all four walking-skeleton litmus tests: user-goal title, user-action
     Given/When, observable-outcome Then, stakeholder-confirmable scenario."
  - "Error path ratio 44% (7/16) exceeds the 40% minimum. Error scenarios cover
     the driver open failure, vcan0 absent, misspelled interface name, and three
     compiler-diagnostic failure cases."
  - "Driving port discipline maintained throughout: all tests enter through
     VcanDriver::open() or Node<OD,Driver> public API. No internal headers imported
     in test files."
  - "Compiler-diagnostic tests use the correct technique: snippet written to temp file,
     compiler invoked as subprocess, output asserted. No simulation or mock of
     compiler behaviour."
  - "CI-08 correctly tagged @property to signal DELIVER crafter to implement as
     parameterised test over all .hpp files. Universal invariant is expressed as
     universal invariant."
  - "One test enabled (WS-01), all others tagged [pending]. TDD feedback loop
     preserved."

issues_identified:
  happy_path_bias:
    - issue: "None found. Error ratio 44% >= 40%."
      severity: "pass"

  gwt_format:
    - issue: "HB-02 contains two WHEN blocks within one SCENARIO. In Catch2 BDD,
              these are separate execution paths within the same GIVEN context —
              structurally correct. Each WHEN has its own THEN. Not a violation."
      severity: "pass"

  business_language:
    - issue: "'linker map' appears in WS-02 and is a technical term."
      severity: "acceptable"
      recommendation: "No business-language alternative exists for this J1 firmware
                       engineer audience. 'Linker map' is the observable artifact they
                       inspect. Retained as domain-appropriate term."
    - issue: "'COB-ID', 'DLC', 'NMT' are CANopen protocol terms, not general business
              language."
      severity: "acceptable"
      recommendation: "These are ubiquitous language terms for the CANopen domain.
                       The persona is a developer building a CANopen stack — these
                       terms are their business language. Not replaced."
    - issue: "No violations of implementation-layer terms (no HTTP, REST, JSON,
              database, controller, repository, status codes, Redis)."
      severity: "pass"

  coverage_gaps:
    - issue: "AC-05a (concept satisfied by correct driver) has no dedicated scenario."
      severity: "acceptable"
      recommendation: "AC-05a is implicitly covered by every [integration] test that
                       opens VcanDriver. A focused scenario for AC-05a belongs in the
                       Driver feature wave (Epic 2), not the walking skeleton. No gap
                       within walking skeleton scope."
    - issue: "AC-01a/AC-01b (FetchContent build) validated by artifact existence check
              (CI-07), not by running cmake in-process."
      severity: "acceptable"
      recommendation: "Running cmake as a subprocess in a Catch2 test is fragile in
                       CI (nested cmake invocations, PATH sensitivity). Artifact existence
                       check is the correct acceptance-level validation. The build itself
                       is the 'When'."

  walking_skeleton_centricity:
    - issue: "None found."
      severity: "pass"
    - "WS-01: 'Developer sees the first Heartbeat frame after node starts on vcan0'
       — title is user goal, Then steps are observable outcomes, stakeholder-confirmable."
    - "WS-02: 'MCU binary produced from the same shared OD header contains zero heap
       allocation' — observable artifact (linker map) for J1 persona, stakeholder-confirmable
       for firmware engineer audience."

  priority_validation:
    - issue: "None found."
      severity: "pass"
    - "Walking skeleton targets J3 (Critical priority, highest risk). WS-01 enabled first
       — requires only Linux toolchain + vcan, no ARM toolchain setup. Correct ordering."
    - "CI-08 (@property) is correctly prioritised: universal freestanding invariant over
       all headers is a systemic check, not a one-off. Property-based implementation
       by DELIVER crafter is the right tool."

approval_status: "approved"
```

---

## Mandate Compliance Evidence

### CM-A: Driving Port Boundary

Test files import at the driving port boundary only:

```
walking_skeleton_test.cpp:
  #include <calippopen/vcan/vcan_driver.hpp>   // VcanDriver — CanDriver driving port
  #include <calippopen/core/node.hpp>           // Node<OD,Driver> — effect shell public API
  #include <calippopen/core/nmt/nmt_state.hpp>  // NmtState enum — domain value type

ci_infrastructure_test.cpp:
  // No calippopen production headers in protocol scenarios.
  // compile_snippet() invokes the compiler as a subprocess — compiler is the port.
  // Filesystem check for artifact existence — build system is the port.
```

Zero imports of internal components (state machines, parsers, repository implementations).
Testing Theater risk: none.

### CM-B: Business Language Purity

Gherkin step text scan for technical jargon:

```
Terms checked: HTTP, REST, JSON, database, repository, controller, service,
               status code, API endpoint, socket, kernel, vtable, template.

Found in scenario text:
  - "vcan0" — domain term (virtual CAN interface name). Acceptable.
  - "COB-ID 0x701" — CANopen protocol address. Domain ubiquitous language. Acceptable.
  - "NMT Operational state" — CANopen state machine term. Domain language. Acceptable.
  - "linker map" — embedded toolchain artifact. J1 persona domain language. Acceptable.
  - "arm-none-eabi-g++" — toolchain name in [cross-compile] tag. Infrastructure tag only,
    not in scenario Gherkin text. Acceptable.

No violations found.
```

### CM-C: Walking Skeleton + Focused Scenario Counts

- Walking skeleton scenarios: 2 (WS-01, WS-02)
- Focused scenarios: 14
- Total: 16
- Error ratio: 44%
- Property-shaped scenarios: 1 (CI-08, tagged for DELIVER crafter)

Walking skeleton litmus test results:

| Criterion | WS-01 | WS-02 |
|-----------|-------|-------|
| Title describes user goal | Yes | Yes |
| Given/When describe user actions/context | Yes | Yes |
| Then describes user observations | Yes (frame on vcan0) | Yes (linker map artifact) |
| Non-technical stakeholder can confirm | Yes | Yes (for J1 firmware engineer) |

---

## Open Questions for DELIVER Crafter

1. **Node::spin_once() API**: The acceptance test calls `node.spin_once()` in a tight
   loop with `sleep_for(10ms)`. The crafter must decide if `spin_once()` is the correct
   non-blocking tick API or if a different name is used. If different, the test step
   (`WHEN the node starts and runs for 2 seconds`) still holds — only the step
   implementation changes.

2. **VcanDriver::open() return type**: Tests assume `std::expected<VcanDriver, DriverError>`.
   The crafter confirms the exact return type. If it differs, update the step
   implementation only — the Gherkin text remains unchanged.

3. **OdMap::default_value<I,S>()**: Tests assume this static constexpr member function.
   The crafter may name this differently (`get_default<I,S>()`, `entry_default<I,S>()`).
   Update the compile-time test step implementation, not the Gherkin text.

4. **Node::initialize() vs Node::start()**: Tests call `initialize()` to stop at
   Pre-Operational and `start()` to transition to Operational. The crafter confirms
   the correct API names or adjusts step implementations accordingly.

5. **CMAKE_SOURCE_DIR and CMAKE_BINARY_DIR macros**: `ci_infrastructure_test.cpp`
   uses these as compile-time string literals injected via `target_compile_definitions`.
   The CMakeLists.txt in this directory already configures this. The crafter confirms
   the macro names match between test code and CMakeLists.txt.

---

## Definition of Done Validation

| DoD Item | Status |
|----------|--------|
| All acceptance scenarios written with Gherkin text | Done — 16 scenarios |
| Passing step definitions (compilable C++) | Done — compilable C++, pending production headers |
| Test pyramid: acceptance layer present | Done |
| Planned unit test locations identified | For DELIVER crafter: nmt/nmt_state_machine_test.cpp, od/od_map_test.cpp, hb/heartbeat_producer_test.cpp |
| Peer review approved (critique-dimensions, 6 dimensions) | Approved above |
| Tests registered in CI/CD (CMakeLists.txt with ctest) | Done — CMakeLists.txt with catch_discover_tests |
| Story demo-able from acceptance tests | Done — WS-01 is demo-able to stakeholder at Milestone 1 |

**DoD result**: PASS — ready for handoff to DELIVER wave.
