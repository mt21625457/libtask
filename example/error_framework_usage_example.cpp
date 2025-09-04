/**
 * @file error_framework_usage_example.cpp
 * @author yangjianbo (yangjianbo@leagsoft.com)
 * @brief Usage examples for co_task error handling framework
 * @version 0.1
 * @date 2023-09-11
 * 
 * @copyright Copyright (c) 2023
 */

#include <iostream>
#include <memory>
#include <functional>
#include <vector>

#include "co_task/error.hpp"
#include "co_task/detail/executor_types.hpp"

using namespace co_task;

// Example 1: Basic error code usage
void basic_error_example() {
    std::cout << "=== Basic Error Code Usage ===" << std::endl;
    
    // Create different types of errors
    auto scheduler_error = make_error_code(scheduler_error_code::scheduler_not_running);
    auto task_error = make_error_code(task_error_code::task_cancelled);
    auto dependency_error = make_error_code(dependency_error_code::circular_dependency);
    auto io_error = make_error_code(io_error_code::connection_refused);
    
    std::cout << "Scheduler error: " << error_to_string(scheduler_error) << std::endl;
    std::cout << "Task error: " << error_to_string(task_error) << std::endl;
    std::cout << "Dependency error: " << error_to_string(dependency_error) << std::endl;
    std::cout << "I/O error: " << error_to_string(io_error) << std::endl;
    
    // Check error types
    std::cout << "Is scheduler error: " << std::boolalpha << is_scheduler_error(scheduler_error) << std::endl;
    std::cout << "Is specific task error: " << std::boolalpha 
              << is_error_type(task_error, task_error_code::task_cancelled) << std::endl;
}

// Example 2: Result type usage
void result_type_example() {
    std::cout << "\n=== Result Type Usage ===" << std::endl;
    
    // Function that might fail
    auto divide = [](int a, int b) -> result<int> {
        if (b == 0) {
            return result<int>(task_error_code::invalid_task);
        }
        return result<int>(a / b);
    };
    
    // Success case
    auto success_result = divide(10, 2);
    if (success_result.has_value()) {
        std::cout << "Division successful: " << success_result.value() << std::endl;
    }
    
    // Error case
    auto error_result = divide(10, 0);
    if (error_result.has_error()) {
        std::cout << "Division failed: " << error_to_string(error_result.error()) << std::endl;
    }
    
    // Using value_or for defaults
    std::cout << "With default: " << error_result.value_or(999) << std::endl;
}

// Example 3: Void result type
void void_result_example() {
    std::cout << "\n=== Void Result Type Usage ===" << std::endl;
    
    auto validate_config = [](const executor_config& config) -> result<void> {
        if (config.thread_count == 0) {
            return result<void>(scheduler_error_code::invalid_thread_count);
        }
        if (config.thread_count > 1000) {
            return result<void>(scheduler_error_code::invalid_configuration);
        }
        return result<void>{}; // Success
    };
    
    // Valid configuration
    executor_config valid_config;
    valid_config.thread_count = 4;
    
    auto valid_result = validate_config(valid_config);
    if (valid_result.has_value()) {
        std::cout << "Configuration is valid" << std::endl;
    }
    
    // Invalid configuration
    executor_config invalid_config;
    invalid_config.thread_count = 0;
    
    auto invalid_result = validate_config(invalid_config);
    if (invalid_result.has_error()) {
        std::cout << "Configuration invalid: " << error_to_string(invalid_result.error()) << std::endl;
    }
}

// Example 4: Error propagation pattern
result<std::string> process_data(const std::vector<int>& data) {
    // Check if data is empty
    if (data.empty()) {
        return result<std::string>(task_error_code::invalid_task);
    }
    
    // Simulate processing that might fail
    int sum = 0;
    for (int value : data) {
        if (value < 0) {
            return result<std::string>(task_error_code::execution_failed);
        }
        sum += value;
    }
    
    return result<std::string>("Processed " + std::to_string(data.size()) + 
                               " items, sum: " + std::to_string(sum));
}

result<std::string> analyze_data(const std::vector<int>& data) {
    // Process the data first
    auto process_result = process_data(data);
    if (process_result.has_error()) {
        return result<std::string>(process_result.error()); // Propagate error
    }
    
    std::string processed = process_result.value();
    return result<std::string>("Analysis: " + processed);
}

void error_propagation_example() {
    std::cout << "\n=== Error Propagation Pattern ===" << std::endl;
    
    // Success case
    std::vector<int> good_data = {1, 2, 3, 4, 5};
    auto success = analyze_data(good_data);
    if (success.has_value()) {
        std::cout << "Success: " << success.value() << std::endl;
    }
    
    // Empty data case
    std::vector<int> empty_data = {};
    auto empty_result = analyze_data(empty_data);
    if (empty_result.has_error()) {
        std::cout << "Empty data error: " << error_to_string(empty_result.error()) << std::endl;
    }
    
    // Invalid data case
    std::vector<int> invalid_data = {1, 2, -3, 4};
    auto invalid_result = analyze_data(invalid_data);
    if (invalid_result.has_error()) {
        std::cout << "Invalid data error: " << error_to_string(invalid_result.error()) << std::endl;
    }
}

// Example 5: Custom error handling with exception conversion
void exception_handling_example() {
    std::cout << "\n=== Exception Handling Example ===" << std::endl;
    
    auto risky_operation = []() -> result<int> {
        try {
            // Simulate some operation that might throw
            std::vector<int> vec;
            vec.resize(1000000000); // Might throw std::bad_alloc
            return result<int>(42);
        } catch (const std::bad_alloc&) {
            return result<int>(scheduler_error_code::memory_allocation_failed);
        } catch (const std::exception& e) {
            std::cout << "Caught std::exception: " << e.what() << std::endl;
            return result<int>(task_error_code::execution_failed);
        } catch (...) {
            return result<int>(task_error_code::execution_failed);
        }
    };
    
    auto op_result = risky_operation();
    if (op_result.has_error()) {
        std::cout << "Operation failed: " << error_to_string(op_result.error()) << std::endl;
    } else {
        std::cout << "Operation succeeded with value: " << op_result.value() << std::endl;
    }
}

// Example 6: Mock scheduler integration showing how errors would be used
class MockScheduler {
private:
    bool running_ = false;
    size_t max_queue_size_ = 100;
    size_t current_queue_size_ = 0;
    
public:
    result<void> start() {
        if (running_) {
            return result<void>(scheduler_error_code::scheduler_already_running);
        }
        
        // Simulate thread creation that might fail
        try {
            running_ = true;
            return result<void>{};
        } catch (const std::system_error&) {
            return result<void>(scheduler_error_code::thread_creation_failed);
        }
    }
    
    result<void> stop() {
        if (!running_) {
            return result<void>(scheduler_error_code::scheduler_not_running);
        }
        
        running_ = false;
        current_queue_size_ = 0;
        return result<void>{};
    }
    
    template<typename F>
    result<void> post(F&& work) {
        if (!running_) {
            return result<void>(scheduler_error_code::scheduler_not_running);
        }
        
        if (current_queue_size_ >= max_queue_size_) {
            return result<void>(scheduler_error_code::work_queue_full);
        }
        
        try {
            // Simulate posting work
            current_queue_size_++;
            std::cout << "Work posted, queue size: " << current_queue_size_ << std::endl;
            return result<void>{};
        } catch (const std::bad_alloc&) {
            return result<void>(scheduler_error_code::memory_allocation_failed);
        }
    }
    
    bool is_running() const { return running_; }
};

void scheduler_integration_example() {
    std::cout << "\n=== Mock Scheduler Integration Example ===" << std::endl;
    
    MockScheduler scheduler;
    
    // Try to post work before starting
    auto post_result = scheduler.post([]() { std::cout << "Working..." << std::endl; });
    if (post_result.has_error()) {
        std::cout << "Failed to post work: " << error_to_string(post_result.error()) << std::endl;
    }
    
    // Start scheduler
    auto start_result = scheduler.start();
    if (start_result.has_value()) {
        std::cout << "Scheduler started successfully" << std::endl;
    }
    
    // Try to start again (should fail)
    auto double_start = scheduler.start();
    if (double_start.has_error()) {
        std::cout << "Double start failed: " << error_to_string(double_start.error()) << std::endl;
    }
    
    // Post some work
    for (int i = 0; i < 5; ++i) {
        auto work_result = scheduler.post([i]() { 
            std::cout << "Executing work item " << i << std::endl; 
        });
        
        if (work_result.has_error()) {
            std::cout << "Failed to post work " << i << ": " 
                      << error_to_string(work_result.error()) << std::endl;
        }
    }
    
    // Stop scheduler
    auto stop_result = scheduler.stop();
    if (stop_result.has_value()) {
        std::cout << "Scheduler stopped successfully" << std::endl;
    }
}

int main() {
    std::cout << "co_task Error Handling Framework Usage Examples\n" << std::endl;
    
    basic_error_example();
    result_type_example();
    void_result_example();
    error_propagation_example();
    exception_handling_example();
    scheduler_integration_example();
    
    std::cout << "\n=== All examples completed successfully ===" << std::endl;
    
    return 0;
}