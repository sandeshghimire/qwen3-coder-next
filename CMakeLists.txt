cmake_minimum_required(VERSION 3.16)
project(kvstore VERSION 1.0.0 LANGUAGES CXX)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Find dependencies
find_package(Protobuf REQUIRED)
find_package(gRPC REQUIRED)
find_package(Threads REQUIRED)

# Set module path for custom CMake modules
list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# ============================================================================
# Protobuf compilation
# ============================================================================

# Generate protobuf and gRPC code from .proto file
set(PROTO_FILES ${CMAKE_SOURCE_DIR}/proto/kvstore.proto)

protobuf_generate(
    PROTO_SRCS
    PROTO_HDRS
    ${PROTO_FILES}
)

grpc_generate(
    GRPC_SRCS
    GRPC_HDRS
    ${PROTO_FILES}
)

# ============================================================================
# Library targets
# ============================================================================

# Create static library for common code
add_library(kvstore_common STATIC
    ${PROTO_SRCS}
    ${PROTO_HDRS}
    ${GRPC_SRCS}
    ${GRPC_HDRS}
    src/subscriber_registry.cpp
    src/kvstore.cpp
    src/kvstore_service.cpp
)

target_include_directories(kvstore_common PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${PROTOBUF_INCLUDE_DIRS}
)

target_link_libraries(kvstore_common PUBLIC
    ${PROTOBUF_LIBRARIES}
    ${GRPC_LIBRARIES}
    Threads::Threads
)

# ============================================================================
# Server executable
# ============================================================================

add_executable(kvstore-server
    src/server.cpp
)

target_include_directories(kvstore-server PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${PROTOBUF_INCLUDE_DIRS}
)

target_link_libraries(kvstore-server PRIVATE
    kvstore_common
)

# ============================================================================
# Client executable
# ============================================================================

add_library(kvstore_client STATIC
    src/client.cpp
)

target_include_directories(kvstore_client PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${PROTOBUF_INCLUDE_DIRS}
)

target_link_libraries(kvstore_client PUBLIC
    kvstore_common
)

add_executable(kvstore-client
    src/client_main.cpp
)

target_include_directories(kvstore-client PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${PROTOBUF_INCLUDE_DIRS}
)

target_link_libraries(kvstore-client PRIVATE
    kvstore_client
)

# ============================================================================
# Installation rules
# ============================================================================

include(GNUInstallDirs)

install(TARGETS kvstore-server kvstore-client
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

install(DIRECTORY include/kvstore
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

# ============================================================================
# Testing
# ============================================================================

option(KVSTORE_BUILD_TESTS "Build tests" ON)

if(KVSTORE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ============================================================================
# Benchmarks
# ============================================================================

option(KVSTORE_BUILD_BENCHMARKS "Build benchmarks" OFF)

if(KVSTORE_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()

# ============================================================================
# Documentation
# ============================================================================

option(KVSTORE_BUILD_DOCS "Build documentation" OFF)

if(KVSTORE_BUILD_DOCS)
    find_package(Doxygen REQUIRED)
    add_subdirectory(docs)
endif()

# ============================================================================
# Code formatting
# ============================================================================

option(KVSTORE_FORMAT_CODE "Format code with clang-format" OFF)

if(KVSTORE_FORMAT_CODE)
    find_program(CLANG_FORMAT clang-format)
    if(CLANG_FORMAT)
        add_custom_target(format
            COMMAND ${CLANG_FORMAT}
            -i
            -style=file
            ${CMAKE_SOURCE_DIR}/include/kvstore/*.h
            ${CMAKE_SOURCE_DIR}/src/*.cpp
            ${CMAKE_SOURCE_DIR}/src/*.h
            ${CMAKE_SOURCE_DIR}/tests/*.cpp
            ${CMAKE_SOURCE_DIR}/benchmarks/*.cpp
            ${CMAKE_SOURCE_DIR}/proto/*.proto
            COMMENT "Formatting code with clang-format"
        )
        
        add_custom_target(check-format
            COMMAND ${CLANG_FORMAT}
            --dry-run
            -style=file
            ${CMAKE_SOURCE_DIR}/include/kvstore/*.h
            ${CMAKE_SOURCE_DIR}/src/*.cpp
            ${CMAKE_SOURCE_DIR}/src/*.h
            ${CMAKE_SOURCE_DIR}/tests/*.cpp
            ${CMAKE_SOURCE_DIR}/benchmarks/*.cpp
            ${CMAKE_SOURCE_DIR}/proto/*.proto
            COMMENT "Checking code format with clang-format"
        )
    endif()
endif()

# ============================================================================
# Static analysis
# ============================================================================

option(KVSTORE_CHECK_CODE "Run static analysis with clang-tidy" OFF)

if(KVSTORE_CHECK_CODE)
    find_program(CLANG_TIDY clang-tidy)
    if(CLANG_TIDY)
        add_custom_target(check
            COMMAND ${CLANG_TIDY}
            -p=${CMAKE_BINARY_DIR}
            ${CMAKE_SOURCE_DIR}/include/kvstore/*.h
            ${CMAKE_SOURCE_DIR}/src/*.cpp
            ${CMAKE_SOURCE_DIR}/src/*.h
            ${CMAKE_SOURCE_DIR}/tests/*.cpp
            ${CMAKE_SOURCE_DIR}/benchmarks/*.cpp
            COMMENT "Running clang-tidy static analysis"
        )
    endif()
endif()

# ============================================================================
# Packaging
# ============================================================================

set(CPACK_PACKAGE_NAME "kvstore")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION "A production-ready gRPC key-value store service")
set(CPACK_PACKAGE_VENDOR "KVStore Team")
set(CPACK_PACKAGE_CONTACT "support@kvstore.example.com")
set(CPACK_PACKAGE_LICENSE "MIT")

# Debian/Ubuntu package
set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libprotobuf23, libgrpc++1.50")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "KVStore Team")
set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "amd64")

# RPM package
set(CPACK_RPM_PACKAGE_LICENSE "MIT")
set(CPACK_RPM_PACKAGE_REQUIRES "protobuf, glibc, libstdc++")
set(CPACK_RPM_PACKAGE_ARCHITECTURE "x86_64")

# IPK package (OpenWrt)
set(CPACK_IPK_PACKAGE_DEPENDS "protobuf, libgrpc++")
set(CPACK_IPK_PACKAGE_MAINTAINER "KVStore Team")

# Include CPack
include(CPack)
