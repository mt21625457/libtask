/**
 * @file co_task.hpp
 * @brief Main header for co_task framework - Modern ASIO-based C++ coroutine task scheduling
 * @author Claude Code Assistant
 * @date 2025-09-04
 * 
 * @copyright Copyright (c) 2025
 * 
 */

#pragma once

// Core components
#include "scheduler.hpp"
#include "error.hpp" 
#include "context.hpp"

// Implementation details (optional, included automatically)
#include "detail/executor_types.hpp"

/**
 * @namespace co_task
 * @brief Modern ASIO-based C++ coroutine task scheduling framework
 * 
 * The co_task framework provides a simplified, high-performance alternative
 * to the existing libtask architecture. It features:
 * 
 * - ASIO-native design with full ecosystem compatibility
 * - Header-only library for easy integration
 * - Type-safe error handling without exceptions
 * - Comprehensive task context system
 * - Priority-aware scheduling with multiple executor types
 * - Thread-safe operations throughout
 * 
 * @example Basic Usage
 * @code
 * #include "co_task/co_task.hpp"
 * 
 * int main() {
 *     // Create scheduler
 *     auto sched = co_task::create_scheduler();
 *     
 *     // Start scheduler
 *     auto result = sched.try_start();
 *     if (result.has_error()) {
 *         std::cerr << "Failed to start: " << co_task::error_to_string(result.error()) << std::endl;
 *         return 1;
 *     }
 *     
 *     // Post work
 *     sched.post([]() {
 *         std::cout << "Hello from co_task!" << std::endl;
 *     });
 *     
 *     // Keep alive
 *     std::this_thread::sleep_for(std::chrono::seconds(1));
 *     
 *     return 0;
 * }
 * @endcode
 */
namespace co_task {

/**
 * @brief Version information
 */
namespace version {
    constexpr int major = 1;
    constexpr int minor = 0;
    constexpr int patch = 0;
    constexpr const char* string = "1.0.0";
}

} // namespace co_task