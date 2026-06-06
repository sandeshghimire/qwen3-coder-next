cmake_minimum_required(VERSION 3.16)

# Find Google Benchmark
find_package(benchmark REQUIRED)

# ============================================================================
# Latency Benchmarks
# ============================================================================

add_executable(bench_latency
    bench_latency.cpp
)

target_include_directories(bench_latency PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(bench_latency PRIVATE
    kvstore_common
    kvstore_client
    benchmark::benchmark
    Threads::Threads
)

# ============================================================================
# Throughput Benchmarks
# ============================================================================

add_executable(bench_throughput
    bench_throughput.cpp
)

target_include_directories(bench_throughput PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(bench_throughput PRIVATE
    kvstore_common
    kvstore_client
    benchmark::benchmark
    Threads::Threads
)

# ============================================================================
# Pub/Sub Scaling Benchmarks
# ============================================================================

add_executable(bench_pubsub_scaling
    bench_pubsub_scaling.cpp
)

target_include_directories(bench_pubsub_scaling PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(bench_pubsub_scaling PRIVATE
    kvstore_common
    kvstore_client
    benchmark::benchmark
    Threads::Threads
)

# ============================================================================
# Concurrency Scaling Benchmarks
# ============================================================================

add_executable(bench_concurrency_scaling
    bench_concurrency_scaling.cpp
)

target_include_directories(bench_concurrency_scaling PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(bench_concurrency_scaling PRIVATE
    kvstore_common
    kvstore_client
    benchmark::benchmark
    Threads::Threads
)

# ============================================================================
# Payload Size Benchmarks
# ============================================================================

add_executable(bench_payload_size
    bench_payload_size.cpp
)

target_include_directories(bench_payload_size PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(bench_payload_size PRIVATE
    kvstore_common
    kvstore_client
    benchmark::benchmark
    Threads::Threads
)
