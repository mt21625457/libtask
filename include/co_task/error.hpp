/**
 * @file error.hpp
 * @author yangjianbo (yangjianbo@leagsoft.com)
 * @brief Comprehensive std::error_code-based error handling framework for co_task
 * @version 0.1
 * @date 2023-09-11
 * 
 * @copyright Copyright (c) 2023
 */

#pragma once

#include <system_error>
#include <string>
#include <string_view>
#include <type_traits>

namespace co_task {

// Forward declarations
class scheduler_error_category;
class task_error_category;
class dependency_error_category;

/**
 * @brief Scheduler-specific error codes
 */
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

/**
 * @brief Task-specific error codes
 */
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

/**
 * @brief Dependency-related error codes
 */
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

/**
 * @brief I/O-related error codes
 */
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

/**
 * @brief Scheduler error category implementation
 */
class scheduler_error_category : public std::error_category {
public:
    const char* name() const noexcept override {
        return "co_task::scheduler";
    }

    std::string message(int ev) const override {
        switch (static_cast<scheduler_error_code>(ev)) {
            case scheduler_error_code::success:
                return "Success";
            case scheduler_error_code::scheduler_not_running:
                return "Scheduler is not running";
            case scheduler_error_code::scheduler_already_running:
                return "Scheduler is already running";
            case scheduler_error_code::invalid_configuration:
                return "Invalid scheduler configuration";
            case scheduler_error_code::thread_creation_failed:
                return "Failed to create worker thread";
            case scheduler_error_code::thread_pool_exhausted:
                return "Thread pool is exhausted";
            case scheduler_error_code::work_queue_full:
                return "Work queue is full";
            case scheduler_error_code::shutdown_timeout:
                return "Scheduler shutdown timeout";
            case scheduler_error_code::invalid_thread_count:
                return "Invalid thread count specified";
            case scheduler_error_code::memory_allocation_failed:
                return "Memory allocation failed";
            case scheduler_error_code::execution_failed:
                return "Scheduler execution failed";
            default:
                return "Unknown scheduler error";
        }
    }

    static const scheduler_error_category& instance() {
        static scheduler_error_category category;
        return category;
    }
};

/**
 * @brief Task error category implementation
 */
class task_error_category : public std::error_category {
public:
    const char* name() const noexcept override {
        return "co_task::task";
    }

    std::string message(int ev) const override {
        switch (static_cast<task_error_code>(ev)) {
            case task_error_code::success:
                return "Success";
            case task_error_code::invalid_task:
                return "Invalid task";
            case task_error_code::task_cancelled:
                return "Task was cancelled";
            case task_error_code::task_timeout:
                return "Task execution timeout";
            case task_error_code::execution_failed:
                return "Task execution failed";
            case task_error_code::task_not_found:
                return "Task not found";
            case task_error_code::task_already_running:
                return "Task is already running";
            case task_error_code::task_dependency_failed:
                return "Task dependency failed";
            case task_error_code::invalid_priority:
                return "Invalid task priority";
            case task_error_code::task_queue_full:
                return "Task queue is full";
            case task_error_code::coroutine_exception:
                return "Coroutine threw an exception";
            default:
                return "Unknown task error";
        }
    }

    static const task_error_category& instance() {
        static task_error_category category;
        return category;
    }
};

/**
 * @brief Dependency error category implementation
 */
class dependency_error_category : public std::error_category {
public:
    const char* name() const noexcept override {
        return "co_task::dependency";
    }

    std::string message(int ev) const override {
        switch (static_cast<dependency_error_code>(ev)) {
            case dependency_error_code::success:
                return "Success";
            case dependency_error_code::circular_dependency:
                return "Circular dependency detected";
            case dependency_error_code::dependency_not_found:
                return "Dependency not found";
            case dependency_error_code::dependency_failed:
                return "Dependency execution failed";
            case dependency_error_code::dependency_timeout:
                return "Dependency execution timeout";
            case dependency_error_code::invalid_dependency_graph:
                return "Invalid dependency graph";
            case dependency_error_code::dependency_resolution_failed:
                return "Dependency resolution failed";
            case dependency_error_code::max_dependency_depth_exceeded:
                return "Maximum dependency depth exceeded";
            default:
                return "Unknown dependency error";
        }
    }

    static const dependency_error_category& instance() {
        static dependency_error_category category;
        return category;
    }
};

/**
 * @brief I/O error category implementation
 */
class io_error_category : public std::error_category {
public:
    const char* name() const noexcept override {
        return "co_task::io";
    }

    std::string message(int ev) const override {
        switch (static_cast<io_error_code>(ev)) {
            case io_error_code::success:
                return "Success";
            case io_error_code::io_operation_failed:
                return "I/O operation failed";
            case io_error_code::connection_refused:
                return "Connection refused";
            case io_error_code::network_unreachable:
                return "Network unreachable";
            case io_error_code::timeout_expired:
                return "Timeout expired";
            case io_error_code::buffer_overflow:
                return "Buffer overflow";
            case io_error_code::invalid_file_descriptor:
                return "Invalid file descriptor";
            case io_error_code::permission_denied:
                return "Permission denied";
            default:
                return "Unknown I/O error";
        }
    }

    static const io_error_category& instance() {
        static io_error_category category;
        return category;
    }
};

// Error code creation functions
inline std::error_code make_error_code(scheduler_error_code e) {
    return std::error_code(static_cast<int>(e), scheduler_error_category::instance());
}

inline std::error_code make_error_code(task_error_code e) {
    return std::error_code(static_cast<int>(e), task_error_category::instance());
}

inline std::error_code make_error_code(dependency_error_code e) {
    return std::error_code(static_cast<int>(e), dependency_error_category::instance());
}

inline std::error_code make_error_code(io_error_code e) {
    return std::error_code(static_cast<int>(e), io_error_category::instance());
}

// Condition helpers for error checking
inline std::error_condition make_error_condition(scheduler_error_code e) {
    return std::error_condition(static_cast<int>(e), scheduler_error_category::instance());
}

inline std::error_condition make_error_condition(task_error_code e) {
    return std::error_condition(static_cast<int>(e), task_error_category::instance());
}

inline std::error_condition make_error_condition(dependency_error_code e) {
    return std::error_condition(static_cast<int>(e), dependency_error_category::instance());
}

inline std::error_condition make_error_condition(io_error_code e) {
    return std::error_condition(static_cast<int>(e), io_error_category::instance());
}

/**
 * @brief Error handling result type that combines value and error
 * @tparam T The value type
 */
template<typename T>
class result {
private:
    union {
        T value_;
        std::error_code error_;
    };
    bool has_value_;

public:
    result() : has_value_(false) {
        new(&error_) std::error_code();
    }

    result(const T& value) : has_value_(true) {
        new(&value_) T(value);
    }

    result(T&& value) : has_value_(true) {
        new(&value_) T(std::move(value));
    }

    result(const std::error_code& error) : has_value_(false) {
        new(&error_) std::error_code(error);
    }

    result(std::error_code&& error) : has_value_(false) {
        new(&error_) std::error_code(std::move(error));
    }

    template<typename ErrorCode>
    result(ErrorCode ec, typename std::enable_if<
        std::is_same_v<ErrorCode, scheduler_error_code> ||
        std::is_same_v<ErrorCode, task_error_code> ||
        std::is_same_v<ErrorCode, dependency_error_code> ||
        std::is_same_v<ErrorCode, io_error_code>
    >::type* = nullptr) : has_value_(false) {
        new(&error_) std::error_code(make_error_code(ec));
    }

    ~result() {
        if (has_value_) {
            value_.~T();
        } else {
            error_.~error_code();
        }
    }

    result(const result& other) : has_value_(other.has_value_) {
        if (has_value_) {
            new(&value_) T(other.value_);
        } else {
            new(&error_) std::error_code(other.error_);
        }
    }

    result(result&& other) noexcept : has_value_(other.has_value_) {
        if (has_value_) {
            new(&value_) T(std::move(other.value_));
        } else {
            new(&error_) std::error_code(std::move(other.error_));
        }
    }

    result& operator=(const result& other) {
        if (this != &other) {
            this->~result();
            new(this) result(other);
        }
        return *this;
    }

    result& operator=(result&& other) noexcept {
        if (this != &other) {
            this->~result();
            new(this) result(std::move(other));
        }
        return *this;
    }

    bool has_value() const noexcept { return has_value_; }
    bool has_error() const noexcept { return !has_value_; }
    
    explicit operator bool() const noexcept { return has_value_; }

    const T& value() const& {
        if (!has_value_) {
            throw std::system_error(error_, "result has no value");
        }
        return value_;
    }

    T& value() & {
        if (!has_value_) {
            throw std::system_error(error_, "result has no value");
        }
        return value_;
    }

    T&& value() && {
        if (!has_value_) {
            throw std::system_error(error_, "result has no value");
        }
        return std::move(value_);
    }

    const std::error_code& error() const& {
        if (has_value_) {
            static std::error_code success_error;
            return success_error;
        }
        return error_;
    }

    std::error_code error() && {
        if (has_value_) {
            return std::error_code{};
        }
        return std::move(error_);
    }

    template<typename U>
    T value_or(U&& default_value) const& {
        return has_value_ ? value_ : static_cast<T>(std::forward<U>(default_value));
    }

    template<typename U>
    T value_or(U&& default_value) && {
        return has_value_ ? std::move(value_) : static_cast<T>(std::forward<U>(default_value));
    }
};

/**
 * @brief Specialization for void results
 */
template<>
class result<void> {
private:
    std::error_code error_;
    bool has_value_;

public:
    result() : has_value_(true) {}

    result(const std::error_code& error) : error_(error), has_value_(!error) {}

    result(std::error_code&& error) : error_(std::move(error)), has_value_(!error_) {}

    template<typename ErrorCode>
    result(ErrorCode ec, typename std::enable_if<
        std::is_same_v<ErrorCode, scheduler_error_code> ||
        std::is_same_v<ErrorCode, task_error_code> ||
        std::is_same_v<ErrorCode, dependency_error_code> ||
        std::is_same_v<ErrorCode, io_error_code>
    >::type* = nullptr) : error_(make_error_code(ec)), has_value_(!error_) {}

    bool has_value() const noexcept { return has_value_; }
    bool has_error() const noexcept { return !has_value_; }
    
    explicit operator bool() const noexcept { return has_value_; }

    void value() const {
        if (!has_value_) {
            throw std::system_error(error_, "result has error");
        }
    }

    const std::error_code& error() const& { return error_; }
    std::error_code error() && { return std::move(error_); }
};

// Convenience type aliases
template<typename T>
using expected = result<T>;

// Utility functions for error checking
inline bool is_scheduler_error(const std::error_code& ec) {
    return ec.category() == scheduler_error_category::instance();
}

inline bool is_task_error(const std::error_code& ec) {
    return ec.category() == task_error_category::instance();
}

inline bool is_dependency_error(const std::error_code& ec) {
    return ec.category() == dependency_error_category::instance();
}

inline bool is_io_error(const std::error_code& ec) {
    return ec.category() == io_error_category::instance();
}

/**
 * @brief Check if error is of specific type
 */
template<typename ErrorCode>
bool is_error_type(const std::error_code& ec, ErrorCode expected) {
    return ec == make_error_code(expected);
}

/**
 * @brief Convert error code to string with category information
 */
inline std::string error_to_string(const std::error_code& ec) {
    if (!ec) {
        return "Success";
    }
    return std::string(ec.category().name()) + ": " + ec.message();
}

/**
 * @brief Error handling macro for early return on error
 */
#define CO_TASK_TRY(expr) \
    do { \
        auto __result = (expr); \
        if (__result.has_error()) { \
            return __result.error(); \
        } \
    } while(0)

/**
 * @brief Error handling macro for value extraction with early return
 */
#define CO_TASK_TRY_VALUE(var, expr) \
    auto __result_##var = (expr); \
    if (__result_##var.has_error()) { \
        return __result_##var.error(); \
    } \
    auto var = std::move(__result_##var.value())

} // namespace co_task

// Enable error_code conversions in std namespace
namespace std {
    template<>
    struct is_error_code_enum<co_task::scheduler_error_code> : true_type {};
    
    template<>
    struct is_error_code_enum<co_task::task_error_code> : true_type {};
    
    template<>
    struct is_error_code_enum<co_task::dependency_error_code> : true_type {};
    
    template<>
    struct is_error_code_enum<co_task::io_error_code> : true_type {};
}