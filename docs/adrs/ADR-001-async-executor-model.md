# ADR-001: Async Executor Model

**Status**: Accepted
**Date**: 2026-03-01
**Deciders**: Morgan (solution architect), project owner
**References**: FR-10, NFR-07, J2

---

## Context

calippopen's Linux layer (calippopen::linux) provides an async SDO client (`co_await node.sdo_upload<>(...)`) and timer-driven protocol services (Heartbeat, TPDO retransmission). These require an async runtime: something that can schedule work, fire timers, and drive coroutines.

The key tension: NFR-07 states that `calippopen::core` shall have **zero runtime dependencies** beyond the freestanding C++ standard library. By extension, `calippopen::linux` should minimize external library dependencies to remain adoptable in diverse Linux codebases that may already have their own async runtime (Asio, stdexec, libuv, a custom event loop).

The question is: what async model does calippopen provide, and how much does it prescribe?

---

## Decision

**Custom `Executor` concept: calippopen defines a minimal concept, users inject their own runtime. calippopen::linux has zero external runtime library dependencies.**

The `Executor` concept defines the smallest API surface that calippopen needs from an async runtime. Callers satisfy this concept with whatever executor they already have (Asio `io_context`, stdexec scheduler, bare-metal RTOS timer, or a trivial single-threaded loop). calippopen ships no Executor implementation — only the concept definition and optional thin adapter headers.

---

## Executor Concept API Surface (Architecture-Level)

The concept defines three capabilities. These are semantic requirements, not implementation prescriptions — the crafter decides exact concept syntax and constraint expressions.

### Capability 1: Deferred work posting

Post a callable to run on the executor's thread/context. Used for: dispatching received frames to the protocol loop without blocking the receive path.

```
Requirement: post(Callable&&) -> void
Semantics: Callable is invoked on the executor's execution context, not necessarily the calling thread.
           Callable must be callable with no arguments.
           Thread-safety: post() must be safe to call from any thread.
```

### Capability 2: Timer scheduling

Schedule a callable after a duration. Used for: Heartbeat period, SDO timeout, TPDO retransmission timer.

```
Requirement: schedule_after(Duration, Callable&&) -> CancellationToken
Semantics: Callable is invoked once after Duration elapses, on the executor's execution context.
           CancellationToken::cancel() prevents the callable from firing if not yet elapsed.
           Duration: std::chrono::duration (any specialization).
           Callable: callable with no arguments.
```

### Capability 3: Coroutine scheduler (optional, for SDO client awaitables)

The SDO client returns an awaitable that suspends the caller's coroutine until a response frame arrives or a timeout fires. This capability is needed for `co_await node.sdo_upload<>()`.

```
Requirement: an "awaitable factory" or the executor satisfies std::execution::scheduler (P2300)
             OR calippopen::linux provides an awaitable type that internally uses post() + schedule_after()
             to suspend/resume the coroutine.
Semantics: The awaitable must be compatible with C++20 co_await semantics.
           The awaitable's await_suspend stores the coroutine handle and posts resumption via post().
```

For capability 3, calippopen::linux provides its own awaitable implementation built on top of capabilities 1 and 2. The SDO client awaitable does not require the Executor to implement coroutine scheduling natively — it uses `post()` and `schedule_after()` internally. This means any executor satisfying capabilities 1 and 2 automatically enables `co_await` SDO.

### Satisfying the Concept

The following standard runtimes satisfy the concept with thin adapters:

| Runtime | post() | schedule_after() | Adapter needed |
|---------|--------|-----------------|---------------|
| Asio `io_context` | `io_ctx.post(fn)` | `steady_timer` | Thin wrapper header |
| stdexec / libunifex | `ex::post(sched, fn)` | via `ex::schedule_after` | Thin wrapper header |
| POSIX `timerfd` + epoll loop | Custom event loop | Custom timer registration | User-provided adapter |
| Bare-metal RTOS timer + ISR | Task notification | Timer callback | User-provided adapter |

calippopen ships adapter headers for Asio and (optionally) stdexec in `include/calippopen/linux/adapters/`. These are optional include headers, not required dependencies.

---

## Rationale

### Why Not Asio Directly (Option A)

Asio (Boost.Asio standalone or boost::asio) is the most widely used C++ async library on Linux, battle-tested, with excellent coroutine support and MIT/BSL license. If calippopen committed to Asio:

- calippopen::linux would pull in Asio as a required dependency (via FetchContent or system package)
- Users who already use stdexec, libuv, or a company-internal event loop would face a conflict or be forced to bridge two runtimes
- Asio's header-only mode is large (~400 headers); it adds to CI build time for MCU-focused users who only use calippopen::core
- The "zero extra dependency" design goal for Linux is achievable — committing to Asio is a choice, not a necessity

The custom concept approach does not prevent Asio users from using Asio — they just pass an Asio-wrapping Executor. They get identical ergonomics.

### Why Not P2300 std::execution (Option B)

P2300 (`std::execution`, libunifex, stdexec) is the standard-track async model targeting C++26. It is the right long-term direction. However:

- As of 2026, P2300 ABI and API are still in flux; stdexec releases break API compatibility between minor versions
- Committing to P2300 as a required dependency locks users into a pre-standard ABI with churn risk
- P2300 has a steeper learning curve than `io_context`; the custom concept provides a simpler onramp for Asio users who are the majority of the Linux C++ embedded audience
- calippopen's Executor concept is P2300-compatible: a P2300 scheduler satisfies the concept trivially. When std::execution lands in C++26, the concept can be retired in favor of the standard concept with no user-visible API change.

### Why Custom Concept (Option C) Wins

- Zero external runtime dependency in calippopen::linux
- Adoptable by any async runtime without conflicts
- Users bring their existing runtime — no forced migration
- Compatible with future std::execution standardization
- Simpler for MCU-adjacent Linux teams who may not have a strong async runtime preference

---

## Consequences

**Positive**:
- calippopen::linux has zero runtime library dependencies (only Linux syscalls)
- Adoptable alongside any existing C++ async framework
- Forward-compatible with C++26 std::execution
- Users with Asio, stdexec, libuv, or a custom loop all get first-class support

**Negative**:
- Users must write a thin adapter if their runtime does not already have a calippopen adapter header (estimated: ~30 lines of C++)
- The concept API surface must be stable — breaking the Executor concept breaks all user adapters. Any future extension must be additive.
- Coroutine awaitable implementation in calippopen::linux is non-trivial to get right (co_await interaction with manual scheduling requires careful handle management)

---

## Alternatives Considered

### Alternative 1: Asio as required dependency (Option A)
- What: Require standalone Asio (header-only, MIT) as a FetchContent dependency of calippopen::linux
- Expected impact: Solves async model completely for the ~60% of Linux C++ developers already using Asio. Excellent coroutine support built in.
- Why insufficient: Forces Asio on users of stdexec, libuv, and company-internal event loops. Adds 400+ header files to builds. Conflicts with principle of minimal dependency surface. Custom concept achieves the same result for Asio users with a thin adapter.

### Alternative 2: P2300 std::execution (Option B)
- What: Require stdexec (libunifex or reference implementation) as dependency; express async model as P2300 scheduler
- Expected impact: Future-proof; correctly aligned with C++26 direction. Would enable zero-overhead composition via sender/receiver.
- Why insufficient: P2300 API churn risk before C++26 standardization. Higher adoption barrier than Asio for embedded Linux teams. calippopen's Executor concept is P2300-forward-compatible — stdexec satisfies the concept today without committing to stdexec as a required dependency.

### Alternative 3: Callback-only (no coroutines)
- What: Replace co_await SDO client with callback-based API. No async model needed.
- Expected impact: Eliminates async complexity entirely. Solves ~40% of J2 (the typed-PDO and SocketCAN parts) without the coroutine SDO.
- Why insufficient: JTBD J2 explicitly names `co_await SDO` as a primary pull factor. Callback-based SDO is the exact push factor (existing pain) that J2 users are fleeing. This alternative solves the wrong problem.
