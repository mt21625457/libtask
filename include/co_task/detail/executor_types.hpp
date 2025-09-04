/**
 * @file executor_types.hpp
 * @author yangjianbo (yangjianbo@leagsoft.com)
 * @brief Executor types and priority definitions for co_task scheduler
 * @version 0.1
 * @date 2023-09-11
 * 
 * @copyright Copyright (c) 2023
 */

#pragma once

#include <cstdint>
#include <string>

namespace co_task {

/**
 * @brief Executor types for different workload characteristics
 */
enum class executor_type : std::uint8_t {
    cpu_bound,  ///< CPU-intensive tasks
    io_bound,   ///< I/O-bound tasks  
    mixed,      ///< Mixed workload
    realtime    ///< Real-time sensitive tasks
};

/**
 * @brief Priority levels for task scheduling (5-level system)
 */
enum class priority : std::uint8_t {
    lowest = 0,   ///< Lowest priority
    low = 1,      ///< Low priority
    normal = 2,   ///< Normal priority (default)
    high = 3,     ///< High priority
    highest = 4   ///< Highest priority
};

/**
 * @brief Task execution configuration
 */
struct executor_config {
    executor_type type{executor_type::mixed};
    priority prio{priority::normal};
    std::uint32_t thread_count{1};
    std::string name{"co_scheduler"};

    executor_config() = default;
    
    explicit executor_config(executor_type exec_type) 
        : type(exec_type) {}
    
    executor_config(executor_type exec_type, priority prio_level) 
        : type(exec_type), prio(prio_level) {}
    
    executor_config(executor_type exec_type, priority prio_level, std::uint32_t threads)
        : type(exec_type), prio(prio_level), thread_count(threads) {}
    
    executor_config(executor_type exec_type, priority prio_level, std::uint32_t threads, const std::string& scheduler_name)
        : type(exec_type), prio(prio_level), thread_count(threads), name(scheduler_name) {}
};

} // namespace co_task