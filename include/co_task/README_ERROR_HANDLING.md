# co_task Error Handling Framework

A comprehensive std::error_code-based error handling system for the co_task scheduler framework, designed to provide type-safe, efficient error management without C++23 exceptions.

## Overview

This error handling framework provides:
- **std::error_code System**: Standards-compliant error handling compatible with C++17/20
- **Type Safety**: Strong type checking for different error categories at compile time
- **Error Categories**: Organized error types for scheduler, task, dependency, and I/O operations
- **Result Type**: Modern error handling with `result<T>` and `result<void>` types
- **Error Conversion**: Seamless conversion between different error types
- **Performance**: Zero-overhead error handling when no errors occur

## Architecture

### Error Categories

The framework defines four main error categories:

#### 1. Scheduler Errors (`scheduler_error_code`)
```cpp
enum class scheduler_error_code : int {
    success = 0,
    scheduler_not_running = 1,
    scheduler_already_running = 2,
    invalid_configuration = 3,
    thread_creation_failed = 4,
    thread_pool_exhausted = 5,
    work_queue_full = 6,
    shutdown_timeout = 7,
    invalid_thread_count = 8,
    memory_allocation_failed = 9,
    execution_failed = 10
};
```

#### 2. Task Errors (`task_error_code`)
```cpp
enum class task_error_code : int {
    success = 0,
    invalid_task = 1,
    task_cancelled = 2,
    task_timeout = 3,
    execution_failed = 4,
    task_not_found = 5,
    task_already_running = 6,
    task_dependency_failed = 7,
    invalid_priority = 8,
    task_queue_full = 9,
    coroutine_exception = 10
};
```

#### 3. Dependency Errors (`dependency_error_code`)
```cpp
enum class dependency_error_code : int {
    success = 0,
    circular_dependency = 1,
    dependency_not_found = 2,
    dependency_failed = 3,
    dependency_timeout = 4,
    invalid_dependency_graph = 5,
    dependency_resolution_failed = 6,
    max_dependency_depth_exceeded = 7
};
```

#### 4. I/O Errors (`io_error_code`)
```cpp
enum class io_error_code : int {
    success = 0,
    io_operation_failed = 1,
    connection_refused = 2,
    network_unreachable = 3,
    timeout_expired = 4,
    buffer_overflow = 5,
    invalid_file_descriptor = 6,
    permission_denied = 7
};
```

### Result Type

The `result<T>` type provides a modern alternative to exception-based error handling:

```cpp
template<typename T>
class result {
public:
    // Constructors
    result(const T& value);           // Success with value
    result(T&& value);                // Success with moved value
    result(const std::error_code& error);  // Error
    
    // State checking
    bool has_value() const noexcept;
    bool has_error() const noexcept;
    explicit operator bool() const noexcept;
    
    // Value access
    const T& value() const&;          // Throws on error
    T& value() &;
    T&& value() &&;
    
    template<typename U>
    T value_or(U&& default_value) const&;
    
    // Error access
    const std::error_code& error() const&;
    std::error_code error() &&;
};

// Specialization for void
template<>
class result<void> {
    // Similar interface but no value() methods
};
```

## Usage Examples

### Basic Error Creation and Checking

```cpp
#include "co_task/error.hpp"
using namespace co_task;

// Create errors
auto scheduler_error = make_error_code(scheduler_error_code::scheduler_not_running);
auto task_error = make_error_code(task_error_code::task_cancelled);

// Check error types
if (is_scheduler_error(scheduler_error)) {
    std::cout << "Scheduler error: " << error_to_string(scheduler_error) << std::endl;
}

// Check specific error types
if (is_error_type(task_error, task_error_code::task_cancelled)) {
    std::cout << "Task was cancelled" << std::endl;
}
```

### Using Result Types

```cpp
// Function that may fail
result<int> divide(int a, int b) {
    if (b == 0) {
        return result<int>(task_error_code::invalid_task);
    }
    return result<int>(a / b);
}

// Usage
auto result = divide(10, 2);
if (result.has_value()) {
    std::cout << "Result: " << result.value() << std::endl;
} else {
    std::cout << "Error: " << error_to_string(result.error()) << std::endl;
}

// With default values
int value = divide(10, 0).value_or(999);  // Returns 999 on error
```

### Void Results

```cpp
result<void> validate_config(const executor_config& config) {
    if (config.thread_count == 0) {
        return result<void>(scheduler_error_code::invalid_thread_count);
    }
    return result<void>{};  // Success
}

auto validation = validate_config(config);
if (validation.has_error()) {
    std::cout << "Validation failed: " << error_to_string(validation.error()) << std::endl;
}
```

### Error Propagation

```cpp
result<std::string> process_and_analyze(const std::vector<int>& data) {
    // Process data first
    auto process_result = process_data(data);
    if (process_result.has_error()) {
        return result<std::string>(process_result.error()); // Propagate error
    }
    
    // Continue with analysis
    std::string processed = process_result.value();
    return result<std::string>("Analysis: " + processed);
}
```

## Integration with Scheduler

The scheduler class has been enhanced to use the error handling framework:

```cpp
scheduler sched(config);

// Start with error checking
std::error_code ec;
if (!sched.start(ec)) {
    std::cout << "Failed to start: " << error_to_string(ec) << std::endl;
}

// Or using result type
auto start_result = sched.try_start();
if (start_result.has_error()) {
    std::cout << "Start failed: " << error_to_string(start_result.error()) << std::endl;
}

// Post work with error handling
auto post_result = sched.try_post([]() {
    std::cout << "Executing work" << std::endl;
});

if (post_result.has_error()) {
    std::cout << "Post failed: " << error_to_string(post_result.error()) << std::endl;
}
```

## Utility Functions

### Error Type Checking
- `is_scheduler_error(const std::error_code& ec)`
- `is_task_error(const std::error_code& ec)`
- `is_dependency_error(const std::error_code& ec)`
- `is_io_error(const std::error_code& ec)`
- `is_error_type(const std::error_code& ec, ErrorCode expected)`

### Error Conversion
- `make_error_code(scheduler_error_code e)`
- `make_error_code(task_error_code e)`
- `make_error_code(dependency_error_code e)`
- `make_error_code(io_error_code e)`

### Error Display
- `error_to_string(const std::error_code& ec)` - Returns formatted error string with category

## Convenience Macros

The framework provides macros for common error handling patterns:

```cpp
// Early return on error (conceptual - implement as needed)
#define CO_TASK_TRY(expr) \
    do { \
        auto __result = (expr); \
        if (__result.has_error()) { \
            return __result.error(); \
        } \
    } while(0)

// Extract value with early return on error
#define CO_TASK_TRY_VALUE(var, expr) \
    auto __result_##var = (expr); \
    if (__result_##var.has_error()) { \
        return __result_##var.error(); \
    } \
    auto var = std::move(__result_##var.value())
```

## Performance Characteristics

- **Zero overhead when successful**: No allocations or exceptions
- **Compile-time error type checking**: Type safety with no runtime cost
- **Efficient error propagation**: Move semantics for error codes
- **Small memory footprint**: Result types use union for space efficiency
- **Standard compliant**: Uses std::error_code for compatibility

## Thread Safety

- Error categories are thread-safe (singleton pattern)
- Result types are not thread-safe (design for single ownership)
- Error codes can be safely copied between threads
- No global mutable state in the error handling system

## Testing

Comprehensive tests are provided in:
- `example/standalone_error_test.cpp` - Core error handling functionality
- `example/error_handling_test.cpp` - Integration with scheduler
- `example/error_framework_usage_example.cpp` - Usage patterns and examples

## Design Principles

1. **Type Safety**: Compile-time error category checking
2. **Performance**: Zero-overhead success path
3. **Composability**: Easy error propagation and transformation
4. **Standards Compliance**: Built on std::error_code
5. **Clarity**: Clear error messages and categories
6. **Extensibility**: Easy to add new error types and categories

## Future Extensions

The framework is designed to be easily extended with:
- Additional error categories
- Custom error conditions
- Error correlation and tracing
- Structured error data
- Error recovery mechanisms