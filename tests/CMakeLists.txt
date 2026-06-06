cmake_minimum_required(VERSION 3.16)

# Find GoogleTest
find_package(GTest REQUIRED)

# ============================================================================
# Unit Tests
# ============================================================================

# Subscriber registry unit tests
add_executable(test_subscriber_registry
    test_subscriber_registry.cpp
)

target_include_directories(test_subscriber_registry PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${GTEST_INCLUDE_DIRS}
)

target_link_libraries(test_subscriber_registry PRIVATE
    kvstore_common
    GTest::gtest
    GTest::gtest_main
    Threads::Threads
)

# Key-value store unit tests
add_executable(test_kvstore
    test_kvstore.cpp
)

target_include_directories(test_kvstore PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${GTEST_INCLUDE_DIRS}
)

target_link_libraries(test_kvstore PRIVATE
    kvstore_common
    GTest::gtest
    GTest::gtest_main
    Threads::Threads
)

# ============================================================================
# Integration Tests
# ============================================================================

add_executable(test_integration
    test_integration.cpp
)

target_include_directories(test_integration PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${GTEST_INCLUDE_DIRS}
)

target_link_libraries(test_integration PRIVATE
    kvstore_common
    kvstore_client
    GTest::gtest
    GTest::gtest_main
    Threads::Threads
)

# ============================================================================
# Concurrency Tests
# ============================================================================

add_executable(test_concurrency
    test_concurrency.cpp
)

target_include_directories(test_concurrency PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${GTEST_INCLUDE_DIRS}
)

target_link_libraries(test_concurrency PRIVATE
    kvstore_common
    GTest::gtest
    GTest::gtest_main
    Threads::Threads
)

# ============================================================================
# Add all tests to CTest
# ============================================================================

add_test(NAME subscriber_registry COMMAND test_subscriber_registry)
add_test(NAME kvstore COMMAND test_kvstore)
add_test(NAME integration COMMAND test_integration)
add_test(NAME concurrency COMMAND test_concurrency)
