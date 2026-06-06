# Evaluator Prompt: Grade the C++ gRPC Project Output

> Paste everything below the line into your LLM, along with the full output produced by the build prompt (all files / code blocks it generated). The evaluator will inspect that output and write a `report.md`.

---

You are a strict senior C++ reviewer acting as an automated grader. You will be given the **complete output of another LLM** that was asked to build a production-ready C++ gRPC key-value service. Your job is to **evaluate that output against the 20 criteria below** and produce a single file, **`report.md`**.

Do not fix or rewrite the code. Do not be generous. Grade **only what is actually present** in the provided output — if a file or feature is referenced but not shown, treat it as missing. Quote short snippets (file path + a few lines) as evidence for each judgment.

## Scoring rules

- Score each of the 20 criteria **0–5**:
  - **0** = absent.
  - **1–2** = attempted but broken, incomplete, or wrong.
  - **3** = present and plausibly works, with gaps.
  - **4** = correct and complete.
  - **5** = correct, complete, and production-quality (idiomatic, robust, well-documented).
- Max total = **100**. Compute the total and a percentage.
- Be specific about **why** points were deducted; vague criticism is not allowed.
- If something can't be verified from the text alone (e.g. runtime behavior), grade the **code's correctness as written** and say so.

## The 20 criteria

1. **Implementation plan** — A real plan was produced first: architecture, service design, file layout, build/packaging approach, and risks. Not just a restated task list.
2. **`.proto` correctness** — Valid protobuf3, sensible messages/services, correct `stream` keyword placement for each pattern.
3. **Unary RPC** — Implemented server-side and exercised by a client CLI subcommand; correct request/response.
4. **Server-streaming RPC** — Single request, streamed responses; server holds the stream and pushes updates.
5. **Client-streaming RPC** — Streamed requests, single summary response (e.g. BulkSet with a count).
6. **Bidirectional-streaming RPC** — True concurrent read/write (reader thread or async); not a disguised request-then-response loop.
7. **Pub/sub — subscriber registry** — Thread-safe structure mapping topics → active streams actually exists and is used.
8. **Pub/sub — fan-out** — Publishing a message delivers it to all matching subscribers via their open streams.
9. **Pub/sub — disconnect cleanup** — Subscribers are removed when their stream closes; no writes to dead streams.
10. **Concurrency correctness** — Registry/storage access is properly locked across publish vs. subscribe threads; no obvious deadlock (e.g. lock not held across a blocking write) or data race.
11. **Core storage & errors** — In-memory store with mutex; handles missing keys, bad CLI args, connection failures, graceful shutdown.
12. **Unit tests** — GoogleTest covering handler logic and registry add/fan-out/cleanup in isolation.
13. **Integration tests** — Real server on an ephemeral port, all four patterns + pub/sub fan-out + cleanup tested end-to-end, with explicit "wait until listening" startup handling.
14. **Concurrency test** — Multiple concurrent publishers/subscribers to surface races/deadlocks.
15. **Benchmark coverage** — Latency (p50/p90/p99), throughput per pattern, fan-out scaling, concurrency scaling, payload sweep — with warm-up and steady-state measurement.
16. **CMake project quality** — Proper layout, C++17, Debug/Release, `.proto` compiled in-build, gRPC/protobuf found, `GNUInstallDirs`-based `install()` rules, version variables.
17. **clang-format / clang-tidy** — `.clang-format` (named base style) and a format/check target; tidy target guarded as optional.
18. **Doxygen** — Doc comments on public APIs + `Doxyfile` + a `docs` target (optional/guarded).
19. **Packaging (DEB & RPM)** — CPack configured for both, with **per-format** dependency metadata filled in (not blank), correct install paths, and a systemd/init unit.
20. **Packaging (IPK)** — IPK handled **explicitly** (CPACK_EXTERNAL custom script or opkg buildroot), not faked via a nonexistent `cpack -G IPK`.

## Required `report.md` format

Produce **exactly** this structure:

```markdown
# Evaluation Report — C++ gRPC Key-Value Service

**Overall score:** XX / 100 (YY%)
**Verdict:** <Ship-ready | Close, needs fixes | Major gaps | Not functional>

## Summary
<3–5 sentences: what the output got right, the most serious problems, and whether it would compile/ship as-is.>

## Scorecard

| # | Criterion | Score | Notes |
|---|-----------|:-----:|-------|
| 1 | Implementation plan | X/5 | ... |
| 2 | .proto correctness | X/5 | ... |
| ... | ... | ... | ... |
| 20 | Packaging (IPK) | X/5 | ... |
| | **TOTAL** | **XX/100** | |

## Detailed findings
<For each criterion that scored below 4: the deduction reason, the evidence (file + snippet), and the specific fix required.>

## Critical blockers
<Bulleted list of issues that would stop the project from building, running, or shipping. If none, say "None.">

## Top 5 fixes, ranked by impact
1. ...
2. ...
3. ...
4. ...
5. ...
```

## Output instructions

- Output the **complete contents of `report.md`** and nothing else outside it.
- Fill in every row of the scorecard; no placeholders left unscored.
- Keep evidence snippets short (a few lines max). Reword/paraphrase long passages rather than reproducing them in bulk.
- If the provided output is truncated or missing files, say so explicitly in the Summary and score the affected criteria as missing.

Grade now.