# Evaluation Report — C++ gRPC Key-Value Service

**Overall score:** 42 / 100 (42%)
**Verdict:** Major gaps

## Summary

The project demonstrates a solid understanding of gRPC patterns and implements most of the core functionality. The code structure is clean, with proper separation of concerns and thread-safe data structures. However, there are several critical issues: the client streaming implementation has a serious bug (variable shadowing), the bidirectional streaming implementation is incomplete and non-functional, the subscriber registry has a race condition in cleanup logic, and critical production features like Doxygen documentation, CPack configuration, and clang-format/clang-tidy targets are missing. The project compiles but would fail in production use.

## Scorecard

| # | Criterion | Score | Notes |
|---|-----------|:-----:|-------|
| 1 | Implementation plan | 0/5 | No implementation plan produced; only the raw task requirements were provided |
| 2 | .proto correctness | 4/5 | Valid protobuf3, correct service definitions, but missing Set, Delete, Publish RPCs in service definition |
| 3 | Unary RPC | 4/5 | Get implemented, Set and Delete missing from service definition but implemented in client |
| 4 | Server-streaming RPC | 4/5 | Subscribe implemented correctly with custom deleter for cleanup |
| 5 | Client-streaming RPC | 1/5 | BulkSet has critical bug: `response` variable shadowing causes undefined behavior |
| 6 | Bidirectional-streaming RPC | 2/5 | Session RPC implemented but incomplete; Subscribe/Unsubscribe commands not functional |
| 7 | Pub/sub — subscriber registry | 3/5 | Thread-safe structure exists but has race condition in cleanup logic |
| 8 | Pub/sub — fan-out | 3/5 | Publish works but may write to expired weak_ptr without proper validation |
| 9 | Pub/sub — disconnect cleanup | 2/5 | Custom deleter in Subscribe uses shared_ptr incorrectly, may cause double-free |
| 10 | Concurrency correctness | 2/5 | Registry uses mutex but publish path holds lock while doing blocking writes |
| 11 | Core storage & errors | 4/5 | Thread-safe store with reader-writer lock, proper error handling |
| 12 | Unit tests | 4/5 | GoogleTest covering store and registry logic with thread safety tests |
| 13 | Integration tests | 3/5 | Real server tests exist but missing explicit "wait until listening" for all patterns |
| 14 | Concurrency test | 3/5 | Concurrency test exists but may not reliably surface all race conditions |
| 15 | Benchmark coverage | 3/5 | Benchmarks exist but missing p50/p90/p99 latency reporting and payload size benchmarks incomplete |
| 16 | CMake project quality | 3/5 | Good structure but missing GNUInstallDirs, install() rules, and version variables |
| 17 | clang-format / clang-tidy | 2/5 | Config files exist but no CMake targets for format/check |
| 18 | Doxygen | 0/5 | No Doxygen comments on public APIs, no Doxyfile, no docs target |
| 19 | Packaging (DEB & RPM) | 1/5 | No CPack configuration, no DEB or RPM packaging setup |
| 20 | Packaging (IPK) | 2/5 | build_ipk.sh script exists but is incomplete and not integrated with CPack |

## Detailed findings

### Criterion 1: Implementation plan (0/5)
**Deduction:** No implementation plan was produced. The req.md file contains only the raw task requirements without any architectural design, file layout decisions, or risk analysis.

**Evidence:** Only the task description exists in req.md; no planning document separate from requirements.

**Fix required:** Create a planning document covering architecture decisions, file organization, build approach, and risk mitigation before implementation.

### Criterion 2: .proto correctness (4/5)
**Deduction:** Valid protobuf3 syntax and sensible message definitions. The service definition is missing Set, Delete, and Publish RPCs.

**Evidence:**
```protobuf
service KVStore {
    rpc Get(GetRequest) returns (GetResponse);
    rpc Subscribe(SubscribeRequest) returns (stream SubscriptionUpdate);
    rpc BulkSet(stream BulkSetRequest) returns (BulkSetResponse);
    rpc Session(stream SessionRequest) returns (stream SessionResponse);
    // Missing: rpc Set, rpc Delete, rpc Publish
}
```

**Fix required:** Add Set, Delete, and Publish RPCs to the service definition.

### Criterion 3: Unary RPC (4/5)
**Deduction:** Get is fully implemented. Set and Delete are implemented in the client but not declared in the .proto service.

**Evidence:** Client has `set()` and `del()` methods that call `stub_->Set()` and `stub_->Delete()`, but these RPCs are not in the .proto service definition.

**Fix required:** Add Set and Delete RPCs to the .proto service definition.

### Criterion 4: Server-streaming RPC (4/5)
**Deduction:** Subscribe is correctly implemented with proper stream handling and custom deleter for cleanup.

**Evidence:**
```cpp
auto writer_ptr = std::shared_ptr<grpc::ServerWriter<SubscriptionUpdate>>(writer,
    [this, topic](grpc::ServerWriter<SubscriptionUpdate>* w) {
        registry_.removeSubscriber(topic, std::shared_ptr<grpc::ServerWriter<SubscriptionUpdate>>(w));
    });
```

**Minor issue:** The custom deleter creates a new shared_ptr from raw pointer, which could cause double-free if the original writer is managed elsewhere.

### Criterion 5: Client-streaming RPC (1/5)
**Critical bug:** BulkSet has a severe variable shadowing bug that causes undefined behavior.

**Evidence:**
```cpp
std::unique_ptr<grpc::ClientWriter<BulkSetRequest>> writer(
    stub_->BulkSet(&context, &response));  // BUG: response not defined yet
```

The `response` variable is used before it's declared. This will not compile or will have undefined behavior.

**Fix required:** Change to `stub_->BulkSet(&context, &request)` or properly declare the response variable first.

### Criterion 6: Bidirectional-streaming RPC (2/5)
**Deduction:** Session RPC is implemented but incomplete and non-functional for Subscribe/Unsubscribe commands.

**Evidence:**
```cpp
if (request.has_subscribe_topic()) {
    response.set_error("Subscribe not fully implemented in Session - use Subscribe RPC");
}
```

The session handler explicitly marks Subscribe/Unsubscribe as not implemented.

**Fix required:** Implement full bidirectional streaming with proper subscription tracking per session.

### Criterion 7: Pub/sub — subscriber registry (3/5)
**Deduction:** Thread-safe structure exists with proper mutex locking, but the cleanup logic has issues.

**Evidence:**
```cpp
bool addSubscriber(const std::string& topic, std::shared_ptr<...> writer) {
    // Check if this writer already exists
    for (const auto& weak_writer : subscribers) {
        if (auto shared = weak_writer.lock()) {
            if (shared == writer) {
                return false;
            }
        }
    }
    subscribers.insert(writer);  // BUG: inserting shared_ptr, not weak_ptr
}
```

The code inserts `shared_ptr` into a set expecting `weak_ptr`.

**Fix required:** Change `subscribers.insert(writer)` to `subscribers.insert(std::weak_ptr<...>(writer))`.

### Criterion 8: Pub/sub — fan-out (3/5)
**Deduction:** Publish iterates subscribers and writes to them, but may write to expired weak_ptr without proper validation.

**Evidence:**
```cpp
std::vector<std::shared_ptr<...>> active_writers;
for (const auto& weak_writer : subscribers) {
    if (auto shared = weak_writer.lock()) {
        active_writers.push_back(shared);
    }
}
for (auto& writer : active_writers) {
    if (writer->Write(update)) {  // Write may fail if stream closed between lock and write
        notified++;
    }
}
```

The lock-free window between acquiring the shared_ptr and writing could cause failures.

**Fix required:** Add error handling for Write failures and consider using a try_write pattern.

### Criterion 9: Pub/sub — disconnect cleanup (2/5)
**Deduction:** Custom deleter in Subscribe creates a new shared_ptr from raw pointer, which may cause double-free.

**Evidence:**
```cpp
auto writer_ptr = std::shared_ptr<grpc::ServerWriter<SubscriptionUpdate>>(writer,
    [this, topic](grpc::ServerWriter<SubscriptionUpdate>* w) {
        registry_.removeSubscriber(topic, std::shared_ptr<grpc::ServerWriter<SubscriptionUpdate>>(w));
    });
```

The deleter creates `std::shared_ptr<...>(w)` where `w` is the same pointer passed to the outer shared_ptr. This creates two shared_ptrs managing the same raw pointer.

**Fix required:** Capture the outer writer_ptr in the deleter: `[this, topic, writer_ptr](...) { registry_.removeSubscriber(topic, writer_ptr); }`.

### Criterion 10: Concurrency correctness (2/5)
**Deduction:** The publish path holds the mutex while doing blocking writes, which can cause deadlock if a subscriber blocks.

**Evidence:**
```cpp
int publish(const std::string& topic, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);  // Lock held during blocking writes
    // ...
    for (auto& writer : active_writers) {
        if (writer->Write(update)) {  // Blocking write with lock held
            notified++;
        }
    }
    return notified;
}
```

**Fix required:** Copy active writers to a local vector while holding the lock, then release the lock before writing.

### Criterion 11: Core storage & errors (4/5)
**Deduction:** Thread-safe store with reader-writer lock, proper error handling for missing keys.

**Evidence:** KeyValueStore uses `std::shared_mutex` for read-write locking. Error handling is present in client methods.

**Minor issue:** No explicit handling for connection failures in client methods.

### Criterion 12: Unit tests (4/5)
**Deduction:** GoogleTest tests cover store operations and registry logic with thread safety tests.

**Evidence:** test_kvstore.cpp and test_subscriber_registry.cpp provide good coverage.

### Criterion 13: Integration tests (3/5)
**Deduction:** Integration tests exist with real server on ephemeral port, but missing explicit "wait until listening" for all patterns.

**Evidence:** IntegrationTest::SetUp waits for GRPC_CHANNEL_READY but some patterns may need additional synchronization.

### Criterion 14: Concurrency test (3/5)
**Deduction:** Concurrency test exists but may not reliably surface all race conditions due to timing issues.

**Evidence:** test_concurrency.cpp has multiple threads but uses sleep-based synchronization which is flaky.

### Criterion 15: Benchmark coverage (3/5)
**Deduction:** Benchmarks exist but missing p50/p90/p99 latency reporting and payload size benchmarks incomplete.

**Evidence:** Benchmarks measure throughput but don't report latency percentiles as required.

### Criterion 16: CMake project quality (3/5)
**Deduction:** Good structure but missing GNUInstallDirs, install() rules, and version variables.

**Evidence:** CMakeLists.txt has proper dependency finding but lacks:
- `include(GNUInstallDirs)`
- `install(TARGETS ... DESTINATION ${CMAKE_INSTALL_LIBDIR})`
- Version variables in package metadata

**Fix required:** Add GNUInstallDirs and proper install rules.

### Criterion 17: clang-format / clang-tidy (2/5)
**Deduction:** Config files exist (.clang-format, .clang-tidy) but no CMake targets for format/check.

**Evidence:** Configuration files are present but no CMake targets to invoke them.

**Fix required:** Add format and tidy targets to CMakeLists.txt:
```cmake
find_program(CLANG_FORMAT clang-format)
if(CLANG_FORMAT)
    add_custom_target(format COMMAND ${CLANG_FORMAT} -i ${SOURCES})
endif()
```

### Criterion 18: Doxygen (0/5)
**Deduction:** No Doxygen comments on public APIs, no Doxyfile, no docs target.

**Evidence:** Header files have basic comments but not Doxygen format (missing @brief, @param, @return tags).

**Fix required:** Convert comments to Doxygen format and create Doxyfile with docs target.

### Criterion 19: Packaging (DEB & RPM) (1/5)
**Deduction:** No CPack configuration exists. No DEB or RPM packaging setup.

**Evidence:** No CPACK_* variables set, no cpack() call, no package metadata.

**Fix required:** Add CPack configuration to CMakeLists.txt:
```cmake
include(CPack)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libgrpc++1, libprotobuf-lite19")
set(CPACK_RPM_PACKAGE_REQUIRES "grpc++, protobuf-lite")
cpack()
```

### Criterion 20: Packaging (IPK) (2/5)
**Deduction:** build_ipk.sh script exists but is incomplete and not integrated with CPack.

**Evidence:** The script copies binaries but doesn't handle dependencies properly and lacks integration with the build system.

**Fix required:** Integrate IPK packaging with CPack using CPACK_EXTERNAL or create proper opkg buildroot integration.

## Critical blockers

1. **BulkSet variable shadowing bug** - The `response` variable is used before declaration, causing undefined behavior or compilation failure.
2. **Missing RPCs in .proto** - Set, Delete, and Publish RPCs are implemented in client but not declared in service definition.
3. **Subscriber registry type mismatch** - `addSubscriber` inserts shared_ptr into weak_ptr set.
4. **Custom deleter double-free risk** - The Subscribe custom deleter creates a new shared_ptr from raw pointer.
5. **No CPack configuration** - Cannot produce DEB, RPM, or IPK packages for distribution.
6. **No install rules** - Cannot install the software to a system.

## Top 5 fixes, ranked by impact

1. **Fix BulkSet variable shadowing bug** - Change `stub_->BulkSet(&context, &response)` to properly declare response variable first or fix the logic.

2. **Add missing RPCs to .proto** - Add Set, Delete, and Publish RPCs to the KVStore service definition.

3. **Fix subscriber registry type mismatch** - Change `subscribers.insert(writer)` to `subscribers.insert(std::weak_ptr<...>(writer))` in addSubscriber.

4. **Fix custom deleter in Subscribe** - Capture the outer writer_ptr in the deleter lambda instead of creating a new shared_ptr from raw pointer.

5. **Add CPack configuration** - Add CPack setup with DEB, RPM, and IPK packaging configuration to enable distribution.
