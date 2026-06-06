# One-Shot Prompt: Production-Ready C++ gRPC Key-Value Service

> Paste everything below the line into your LLM. It is written as a single self-contained instruction.

---

You are a senior C++ systems engineer. Build a **complete, production-ready, shippable** C++ gRPC application in **one response**. Do not ask me questions — make reasonable decisions, state your assumptions, and deliver the full project.

## Workflow (do this in order, in one response)

1. **First, produce an implementation plan.** Do not skip this. Cover architecture, RPC/service design, file layout, build & packaging approach, and key risks (see "Plan" below).
2. **Then immediately implement everything** — all source, build config, tests, benchmarks, and packaging. Do not stop and wait; this is a single-shot delivery.
3. **End with the exact commands** to build, test, benchmark, format, generate docs, and produce installers.

## The Product

A **key-value store service** exposed over gRPC, with a command-line server and a command-line client. It must double as a **complete reference for every gRPC communication pattern**, including pub/sub.

### gRPC patterns — implement ALL four, each as a distinct RPC

1. **Unary** — `Get(key)` → value (single request, single response).
2. **Server streaming** — `Subscribe(topic)` → stream of updates (single request, response stream). This is the basis of pub/sub.
3. **Client streaming** — `BulkSet(stream of key/values)` → summary count (request stream, single response).
4. **Bidirectional streaming** — `Session(stream ⇄ stream)`: client sends commands/filter changes while concurrently receiving updates on the same connection.

For each: define it correctly in the `.proto` (mind `stream` keyword placement), implement the server handler, and add a client CLI subcommand that exercises it.

### Pub/Sub semantics (built on the streaming RPCs — gRPC has no native broker)

- A `Publish(topic, message)` operation that pushes a message to a topic.
- `Subscribe` (server streaming): client names a topic and receives all subsequent messages published to it.
- Dynamic subscription via the bidirectional `Session` RPC: subscribe/unsubscribe to topics mid-stream while receiving messages.
- **Server-side subscriber registry**: a thread-safe structure mapping topics → active subscriber streams.
- **Fan-out**: on publish, iterate subscribers for that topic and write to each open stream.
- **Cleanup on disconnect**: remove a subscriber when its stream closes — never write to a dead stream.
- **Concurrency**: the publish path and the subscribe/unsubscribe path touch the registry from different threads; protect it with proper locking. Avoid holding a lock while doing a blocking stream write.

### Core storage

- In-memory `std::map` (or `unordered_map`) guarded by a mutex (or reader/writer lock).
- Operations: Set, Get, Delete, plus the streaming/pub-sub operations above.
- Proper error handling: missing keys, connection failures, malformed CLI args, graceful shutdown.

## Tests — must cover everything

Use **GoogleTest** + **CTest**.

1. **Unit tests** — handler logic in isolation: Set/Get/Delete correctness, missing-key errors, and the subscriber registry's add / fan-out / cleanup logic.
2. **Integration tests** — start a real server on an ephemeral port, connect a real client, exercise each pattern end-to-end:
   - Unary: Set then Get returns the value.
   - Server streaming: subscribe, publish, assert delivery.
   - Client streaming: BulkSet N items, assert the count.
   - Bidirectional: send several, assert several back.
   - **Pub/sub fan-out:** two subscribers on one topic both receive a published message.
   - **Cleanup:** a subscriber disconnects; publishing again doesn't crash and the registry shrinks.
3. **Concurrency test** — multiple publishers and subscribers hammering the registry simultaneously to surface races and deadlocks.
4. **Lifecycle handling** — start the server (background thread or subprocess), **wait until it is actually listening** before connecting, tear it down cleanly. Handle the startup race explicitly; no flaky "connection refused."
5. Wire all tests into CTest so `ctest` runs the suite.

## Benchmarks — complete suite (separate targets, kept out of the normal test run)

Consider **Google Benchmark** for micro-latency; hand-rolled timing is fine for throughput.

1. **Latency** — per pattern, report **p50 / p90 / p99** (tail latency, not just average): unary round-trip, and first-message latency on streams.
2. **Throughput** — unary req/sec under sustained load; server-streaming msgs/sec to one subscriber; client-streaming ingest msgs/sec; bidi round-trips/sec.
3. **Pub/sub fan-out scaling** — hold publish rate steady, scale subscribers 1 → 10 → 100 → 1000, measure publish-to-delivery latency and find where it degrades.
4. **Concurrency scaling** — vary concurrent clients (1, 8, 64, 256); report throughput vs. clients to find saturation.
5. **Payload size sweep** — small vs. large messages to expose serialization/transfer cost.

Benchmark correctness rules:
- **Warm-up runs first**, discard the first N iterations (connection setup, cache/allocator warmup).
- **Measure steady state** over a fixed duration or iteration count.
- **Separate load generation from measurement** so the harness isn't the bottleneck.
- Use `std::chrono::steady_clock`; time the right boundaries (exclude client setup from per-call latency).
- Print a clean per-benchmark summary table (pattern, metric, value); optionally emit **CSV** for graphing.

## Production packaging — must be shippable

1. **Formatting / static analysis**
   - `.clang-format` (state the base style, e.g. Google or LLVM) + a `clang-format` CMake target to format/check all sources.
   - `.clang-tidy` + an optional check target.
2. **Documentation**
   - Doxygen comments on all public APIs, classes, and the service interfaces.
   - A `Doxyfile` + a `docs` CMake target generating HTML.
3. **Installers via CPack** (one config driving all formats)
   - **DEB** (`dpkg`) — Debian/Ubuntu, correct deps (gRPC, protobuf runtime), maintainer, description.
   - **RPM** — RHEL/Fedora, equivalent metadata.
   - **IPK** (OpenWrt/embedded) — **not built into CPack**; implement it explicitly via `CPACK_EXTERNAL` with a custom script or an opkg buildroot step. Do **not** pretend `cpack -G IPK` just works.
   - Each package installs server + client to proper paths and includes a systemd unit (or init script) for the server where appropriate.
4. **Dependencies declared per format** — `CPACK_DEBIAN_PACKAGE_DEPENDS` vs `CPACK_RPM_PACKAGE_REQUIRES` use different package names for the same libs; fill in real values, don't leave them blank.
5. **Full CMake project**
   - Layout: `src/`, `include/`, `proto/`, `tests/`, `benchmarks/`, `cmake/`, `packaging/`.
   - C++17. Clean `Debug`/`Release` configs.
   - Compile the `.proto` as part of the build; find gRPC + protobuf.
   - `install()` rules using **`GNUInstallDirs`** (no hardcoded paths).
   - Version variables wired into both the project and package metadata.
   - Format/docs targets **optional** — guard on `find_program(clang-format)` / `find_package(Doxygen)` so builds don't fail where those tools are absent.
6. **Top-level README** listing every command: build, test, benchmark, format, doc-gen, package.

## Plan (produce this first, before any code)

1. **Architecture** — how client, server, and the `.proto` contract fit together.
2. **Service design** — each RPC, its request/response messages, field types, and which gRPC pattern it uses; map each pattern to a concrete feature.
3. **Pub/sub design** — the registry data structure, the fan-out path, disconnect cleanup, and how locking protects the registry across publish vs. subscribe/unsubscribe threads.
4. **File layout** — every file you'll create and its purpose.
5. **Build & packaging approach** — proto compilation, dependency linking, CPack generators (incl. the IPK custom step).
6. **Key risks** — call out bidirectional streaming concurrency (concurrent read/write needs a reader thread or async), the integration-test startup race, and per-format packaging metadata. Note your mitigation for each.

## Output format

- Produce the **plan** first.
- Then output **every file in its own clearly labeled code block**, with its full path as the label (e.g. `proto/kvstore.proto`, `src/server.cpp`, `CMakeLists.txt`, `packaging/ipk/build_ipk.sh`).
- Finish with a **commands** section: proto compile (if manual), configure/build, `ctest`, run benchmarks, format, generate docs, and `cpack` for each installer — plus example client invocations for all four patterns and pub/sub.

**Assume gRPC, protobuf, GoogleTest, and Google Benchmark are installable via the system package manager. State any other assumptions explicitly. Deliver the complete project now.**