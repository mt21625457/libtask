/**
 * @file error_handling_test.cpp
 * @author yangjianbo (yangjianbo@leagsoft.com)
 * @brief Comprehensive tests for co_task error handling framework
 * @version 0.1
 * @date 2023-09-11
 * 
 * @copyright Copyright (c) 2023
 */

#include <iostream>
#include <cassert>
#include <thread>
#include <chrono>
#include <vector>
#include <exception>

#include "co_task/error.hpp"
#include "co_task/scheduler.hpp"

using namespace co_task;

// Test helper macros
#define ASSERT_TRUE(cond) \
    do { \
        if (!(cond)) { \
            std::cerr << "ASSERT_TRUE failed: " << #cond << " at line " << __LINE__ << std::endl; \
            return false; \
        } \
    } while(0)

#define ASSERT_FALSE(cond) \
    do { \
        if (cond) { \
            std::cerr << "ASSERT_FALSE failed: " << #cond << " at line " << __LINE__ << std::endl; \
            return false; \
        } \
    } while(0)

#define ASSERT_EQ(a, b) \
    do { \
        if ((a) != (b)) { \
            std::cerr << "ASSERT_EQ failed: " << #a << " != " << #b << " at line " << __LINE__ << std::endl; \
            return false; \
        } \
    } while(0)

#define ASSERT_NE(a, b) \
    do { \
        if ((a) == (b)) { \
            std::cerr << "ASSERT_NE failed: " << #a << " == " << #b << " at line " << __LINE__ << std::endl; \
            return false; \
        } \
    } while(0)

#define RUN_TEST(test_name) \
    do { \
        std::cout << "Running " << #test_name << "... "; \
        if (test_name()) { \
            std::cout << "PASSED" << std::endl; \
        } else { \
            std::cout << "FAILED" << std::endl; \
            test_failures++; \
        } \
        total_tests++; \
    } while(0)

// Test functions
bool test_error_code_creation() {
    // Test scheduler error codes
    auto scheduler_error = make_error_code(scheduler_error_code::scheduler_not_running);
    ASSERT_TRUE(scheduler_error);
    ASSERT_TRUE(is_scheduler_error(scheduler_error));
    ASSERT_FALSE(is_task_error(scheduler_error));
    
    // Test task error codes
    auto task_error = make_error_code(task_error_code::task_cancelled);
    ASSERT_TRUE(task_error);
    ASSERT_TRUE(is_task_error(task_error));
    ASSERT_FALSE(is_scheduler_error(task_error));
    
    // Test dependency error codes
    auto dep_error = make_error_code(dependency_error_code::circular_dependency);
    ASSERT_TRUE(dep_error);
    ASSERT_TRUE(is_dependency_error(dep_error));
    ASSERT_FALSE(is_task_error(dep_error));
    
    // Test I/O error codes
    auto io_error = make_error_code(io_error_code::connection_refused);
    ASSERT_TRUE(io_error);
    ASSERT_TRUE(is_io_error(io_error));
    ASSERT_FALSE(is_scheduler_error(io_error));
    
    return true;
}

bool test_error_messages() {
    // Test scheduler error messages
    auto scheduler_error = make_error_code(scheduler_error_code::thread_creation_failed);
    ASSERT_EQ(std::string(scheduler_error.category().name()), "co_task::scheduler");
    ASSERT_NE(scheduler_error.message().find("thread"), std::string::npos);
    
    // Test task error messages
    auto task_error = make_error_code(task_error_code::execution_failed);
    ASSERT_EQ(std::string(task_error.category().name()), "co_task::task");
    ASSERT_NE(task_error.message().find("execution"), std::string::npos);
    
    // Test dependency error messages
    auto dep_error = make_error_code(dependency_error_code::dependency_timeout);
    ASSERT_EQ(std::string(dep_error.category().name()), "co_task::dependency");
    ASSERT_NE(dep_error.message().find("timeout"), std::string::npos);
    
    return true;
}

bool test_error_comparison() {
    // Test error type checking
    auto error1 = make_error_code(scheduler_error_code::scheduler_not_running);
    auto error2 = make_error_code(scheduler_error_code::scheduler_not_running);
    auto error3 = make_error_code(scheduler_error_code::invalid_configuration);
    
    ASSERT_TRUE(error1 == error2);
    ASSERT_FALSE(error1 == error3);
    ASSERT_TRUE(is_error_type(error1, scheduler_error_code::scheduler_not_running));
    ASSERT_FALSE(is_error_type(error1, scheduler_error_code::invalid_configuration));
    
    return true;
}

bool test_error_to_string() {
    auto error = make_error_code(task_error_code::task_cancelled);
    std::string error_str = error_to_string(error);
    
    ASSERT_NE(error_str.find("co_task::task"), std::string::npos);
    ASSERT_NE(error_str.find("cancelled"), std::string::npos);
    
    // Test success case
    std::error_code success;
    ASSERT_EQ(error_to_string(success), "Success");
    
    return true;
}

bool test_result_type_with_value() {
    // Test successful result
    result<int> success_result(42);
    ASSERT_TRUE(success_result.has_value());
    ASSERT_FALSE(success_result.has_error());
    ASSERT_TRUE(static_cast<bool>(success_result));
    ASSERT_EQ(success_result.value(), 42);
    ASSERT_EQ(success_result.value_or(0), 42);
    
    // Test error result
    result<int> error_result(task_error_code::task_cancelled);
    ASSERT_FALSE(error_result.has_value());
    ASSERT_TRUE(error_result.has_error());
    ASSERT_FALSE(static_cast<bool>(error_result));
    ASSERT_EQ(error_result.value_or(99), 99);
    
    auto error = error_result.error();
    ASSERT_TRUE(is_task_error(error));
    ASSERT_TRUE(is_error_type(error, task_error_code::task_cancelled));
    
    return true;
}

bool test_result_type_void() {
    // Test successful void result
    result<void> success_result;
    ASSERT_TRUE(success_result.has_value());
    ASSERT_FALSE(success_result.has_error());
    ASSERT_TRUE(static_cast<bool>(success_result));
    
    // Test error void result
    result<void> error_result(scheduler_error_code::scheduler_not_running);
    ASSERT_FALSE(error_result.has_value());
    ASSERT_TRUE(error_result.has_error());
    ASSERT_FALSE(static_cast<bool>(error_result));
    
    auto error = error_result.error();
    ASSERT_TRUE(is_scheduler_error(error));
    
    return true;
}

bool test_result_move_semantics() {
    // Test move construction
    result<std::string> original("test_string");
    result<std::string> moved(std::move(original));
    
    ASSERT_TRUE(moved.has_value());
    ASSERT_EQ(moved.value(), "test_string");
    
    // Test move assignment
    result<std::string> target(task_error_code::invalid_task);
    target = std::move(moved);
    
    ASSERT_TRUE(target.has_value());
    ASSERT_EQ(target.value(), "test_string");
    
    return true;
}

bool test_scheduler_error_integration() {
    // Test scheduler with invalid configuration
    executor_config invalid_config;
    invalid_config.thread_count = 0;
    
    scheduler sched(invalid_config);
    std::error_code ec;
    
    ASSERT_FALSE(sched.start(ec));
    ASSERT_TRUE(ec);
    ASSERT_TRUE(is_scheduler_error(ec));
    ASSERT_TRUE(is_error_type(ec, scheduler_error_code::invalid_thread_count));
    
    return true;
}

bool test_scheduler_try_start() {
    // Test try_start with invalid configuration
    executor_config invalid_config;
    invalid_config.thread_count = 0;
    
    scheduler sched(invalid_config);
    auto result = sched.try_start();
    
    ASSERT_TRUE(result.has_error());
    ASSERT_TRUE(is_scheduler_error(result.error()));
    
    return true;
}

bool test_scheduler_already_running() {
    executor_config config;
    config.thread_count = 1;
    
    scheduler sched(config);
    
    // First start should succeed
    ASSERT_TRUE(sched.start());
    ASSERT_TRUE(sched.is_running());
    
    // Second start should fail
    std::error_code ec;
    ASSERT_FALSE(sched.start(ec));
    ASSERT_TRUE(is_error_type(ec, scheduler_error_code::scheduler_already_running));
    
    sched.stop();
    ASSERT_FALSE(sched.is_running());
    
    return true;
}

bool test_scheduler_post_error_handling() {
    scheduler sched;
    
    // Try to post work when scheduler is not running
    std::error_code ec;
    bool posted = sched.post([]() { 
        std::cout << "This should not execute" << std::endl; 
    }, ec);
    
    ASSERT_FALSE(posted);
    ASSERT_TRUE(is_error_type(ec, scheduler_error_code::scheduler_not_running));
    
    return true;
}

bool test_scheduler_try_post() {
    scheduler sched;
    
    // Try to post work when scheduler is not running
    auto result = sched.try_post([]() { 
        std::cout << "This should not execute" << std::endl; 
    });
    
    ASSERT_TRUE(result.has_error());
    ASSERT_TRUE(is_error_type(result.error(), scheduler_error_code::scheduler_not_running));
    
    return true;
}

bool test_scheduler_excessive_thread_count() {
    executor_config config;
    config.thread_count = 2000; // Exceeds reasonable limit
    
    scheduler sched(config);
    std::error_code ec;
    
    ASSERT_FALSE(sched.start(ec));
    ASSERT_TRUE(is_scheduler_error(ec));
    ASSERT_TRUE(is_error_type(ec, scheduler_error_code::invalid_configuration));
    
    return true;
}

bool test_macro_helpers() {
    // Test CO_TASK_TRY macro simulation (manual test since we can't use the macro in return context)
    auto create_error_result = []() -> result<int> {
        return result<int>(task_error_code::execution_failed);
    };
    
    auto test_function = [&]() -> result<int> {
        auto res = create_error_result();
        if (res.has_error()) {
            return result<int>(res.error());
        }
        return result<int>(42);
    };
    
    auto final_result = test_function();
    ASSERT_TRUE(final_result.has_error());
    ASSERT_TRUE(is_task_error(final_result.error()));
    
    return true;
}

bool test_all_error_categories() {
    // Test all scheduler error codes
    std::vector<scheduler_error_code> scheduler_errors = {
        scheduler_error_code::scheduler_not_running,
        scheduler_error_code::scheduler_already_running,
        scheduler_error_code::invalid_configuration,
        scheduler_error_code::thread_creation_failed,
        scheduler_error_code::thread_pool_exhausted,
        scheduler_error_code::work_queue_full,
        scheduler_error_code::shutdown_timeout,
        scheduler_error_code::invalid_thread_count,
        scheduler_error_code::memory_allocation_failed,
        scheduler_error_code::execution_failed
    };
    
    for (auto code : scheduler_errors) {
        auto ec = make_error_code(code);
        ASSERT_TRUE(ec);
        ASSERT_TRUE(is_scheduler_error(ec));
        ASSERT_FALSE(ec.message().empty());
    }
    
    // Test all task error codes
    std::vector<task_error_code> task_errors = {
        task_error_code::invalid_task,
        task_error_code::task_cancelled,
        task_error_code::task_timeout,
        task_error_code::execution_failed,
        task_error_code::task_not_found,
        task_error_code::task_already_running,
        task_error_code::task_dependency_failed,
        task_error_code::invalid_priority,
        task_error_code::task_queue_full,
        task_error_code::coroutine_exception
    };
    
    for (auto code : task_errors) {
        auto ec = make_error_code(code);
        ASSERT_TRUE(ec);
        ASSERT_TRUE(is_task_error(ec));
        ASSERT_FALSE(ec.message().empty());
    }
    
    // Test all dependency error codes
    std::vector<dependency_error_code> dep_errors = {
        dependency_error_code::circular_dependency,
        dependency_error_code::dependency_not_found,
        dependency_error_code::dependency_failed,
        dependency_error_code::dependency_timeout,
        dependency_error_code::invalid_dependency_graph,
        dependency_error_code::dependency_resolution_failed,
        dependency_error_code::max_dependency_depth_exceeded
    };
    
    for (auto code : dep_errors) {
        auto ec = make_error_code(code);
        ASSERT_TRUE(ec);
        ASSERT_TRUE(is_dependency_error(ec));
        ASSERT_FALSE(ec.message().empty());
    }
    
    // Test all I/O error codes  
    std::vector<io_error_code> io_errors = {
        io_error_code::io_operation_failed,
        io_error_code::connection_refused,
        io_error_code::network_unreachable,
        io_error_code::timeout_expired,
        io_error_code::buffer_overflow,
        io_error_code::invalid_file_descriptor,
        io_error_code::permission_denied
    };
    
    for (auto code : io_errors) {
        auto ec = make_error_code(code);
        ASSERT_TRUE(ec);
        ASSERT_TRUE(is_io_error(ec));
        ASSERT_FALSE(ec.message().empty());
    }
    
    return true;
}

// Integration test for realistic scheduler usage
bool test_scheduler_lifecycle_with_errors() {
    executor_config config;
    config.thread_count = 2;
    config.name = "test_scheduler";
    
    scheduler sched(config);
    
    // Test starting scheduler
    auto start_result = sched.try_start();
    ASSERT_TRUE(start_result.has_value());
    ASSERT_TRUE(sched.is_running());
    
    // Test posting work
    std::atomic<int> counter{0};
    for (int i = 0; i < 5; ++i) {
        auto post_result = sched.try_post([&counter]() {
            counter.fetch_add(1);
        });
        ASSERT_TRUE(post_result.has_value());
    }
    
    // Wait a bit for work to complete
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    // Stop scheduler
    sched.stop();
    ASSERT_FALSE(sched.is_running());
    
    // Verify work was executed
    ASSERT_EQ(counter.load(), 5);
    
    return true;
}

int main() {
    int total_tests = 0;
    int test_failures = 0;
    
    std::cout << "=== co_task Error Handling Framework Tests ===" << std::endl;
    
    RUN_TEST(test_error_code_creation);
    RUN_TEST(test_error_messages);
    RUN_TEST(test_error_comparison);
    RUN_TEST(test_error_to_string);
    RUN_TEST(test_result_type_with_value);
    RUN_TEST(test_result_type_void);
    RUN_TEST(test_result_move_semantics);
    RUN_TEST(test_scheduler_error_integration);
    RUN_TEST(test_scheduler_try_start);
    RUN_TEST(test_scheduler_already_running);
    RUN_TEST(test_scheduler_post_error_handling);
    RUN_TEST(test_scheduler_try_post);
    RUN_TEST(test_scheduler_excessive_thread_count);
    RUN_TEST(test_macro_helpers);
    RUN_TEST(test_all_error_categories);
    RUN_TEST(test_scheduler_lifecycle_with_errors);
    
    std::cout << std::endl;
    std::cout << "=== Test Results ===" << std::endl;
    std::cout << "Total tests: " << total_tests << std::endl;
    std::cout << "Passed: " << (total_tests - test_failures) << std::endl;
    std::cout << "Failed: " << test_failures << std::endl;
    
    if (test_failures == 0) {
        std::cout << "🎉 All tests passed!" << std::endl;
        return 0;
    } else {
        std::cout << "❌ Some tests failed!" << std::endl;
        return 1;
    }
}