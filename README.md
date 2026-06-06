# KVStore - gRPC Key-Value Store Service

A production-ready C++ gRPC key-value store service implementing all four gRPC communication patterns.

## Features

- **All gRPC patterns implemented:**
  - Unary: `Get`, `Set`, `Delete`, `Publish`
  - Server streaming: `Subscribe`
  - Client streaming: `BulkSet`
  - Bidirectional streaming: `Session`

- **Pub/Sub semantics:**
  - Topic-based messaging
  - Fan-out to multiple subscribers
  - Thread-safe subscriber registry

- **In-memory storage:**
  - Thread-safe with reader-writer locks
  - Fast concurrent access

- **Comprehensive testing:**
  - Unit tests
  - Integration tests
  - Concurrency tests
  - Benchmarks

## Build Requirements

- C++17 compatible compiler (GCC 7+, Clang 5+)
- CMake 3.16+
- Protocol Buffers 3.0+
- gRPC 1.30+
- GoogleTest (for tests)
- Google Benchmark (for benchmarks)

## Build Instructions

```bash
# Create build directory
mkdir build && cd build

# Configure
cmake ..

# Build
make -j$(nproc)

# Run tests
ctest

# Run benchmarks (if enabled)
make bench_latency
./bench_latency
```

## Usage

### Start the server

```bash
./kvstore-server
```

The server starts on a random available port by default.

### CLI client

```bash
# Get a value
./kvstore-client get mykey

# Set a value
./kvstore-client set mykey myvalue

# Delete a key
./kvstore-client del mykey

# Publish to a topic
./kvstore-client publish mytopic "Hello, World!"

# Subscribe to a topic
./kvstore-client subscribe mytopic

# Bulk set from file
./kvstore-client bulkset keys.txt

# Bidirectional session
./kvstore-client session
```

### Client options

```
-h, --host <host>    Server host (default: localhost)
-p, --port <port>    Server port (default: 50051)
-v, --verbose        Verbose output
```

## Project Structure

```
.
├── CMakeLists.txt           # Main build configuration
├── proto/
│   └── kvstore.proto        # Protocol buffer definitions
├── include/
│   └── kvstore/
│       ├── kvstore.h        # Key-value store interface
│       ├── subscriber_registry.h  # Pub/sub registry
│       ├── kvstore_service.h      # gRPC service implementation
│       └── client.h         # Client interface
├── src/
│   ├── kvstore.cpp          # Key-value store implementation
│   ├── subscriber_registry.cpp    # Registry implementation
│   ├── kvstore_service.cpp        # gRPC service implementation
│   ├── server.cpp           # Server entry point
│   ├── client.cpp           # Client implementation
│   └── client_main.cpp      # CLI client
├── tests/
│   ├── CMakeLists.txt       # Test configuration
│   ├── test_subscriber_registry.cpp
│   ├── test_kvstore.cpp
│   ├── test_integration.cpp
│   └── test_concurrency.cpp
├── benchmarks/
│   ├── CMakeLists.txt       # Benchmark configuration
│   ├── bench_latency.cpp
│   ├── bench_throughput.cpp
│   ├── bench_pubsub_scaling.cpp
│   ├── bench_concurrency_scaling.cpp
│   └── bench_payload_size.cpp
├── packaging/               # Packaging scripts
└── docs/                    # Doxygen configuration
```

## Testing

```bash
# Run all tests
ctest

# Run specific test
ctest -R subscriber_registry

# Run with verbose output
ctest --verbose
```

## Benchmarks

```bash
# Build benchmarks
cmake -DKVSTORE_BUILD_BENCHMARKS=ON ..
make -j$(nproc)

# Run benchmarks
./bench_latency
./bench_throughput
./bench_pubsub_scaling
./bench_concurrency_scaling
./bench_payload_size
```

## Code Quality

```bash
# Format code
make format

# Check code format
make check-format

# Static analysis
make check
```

## Documentation

```bash
# Generate documentation
make docs

# View documentation
open docs/html/index.html
```

## Packaging

```bash
# Build packages
cpack -G DEB
cpack -G RPM
cpack -G IPK
```

## License

MIT License

## Author

KVStore Team
