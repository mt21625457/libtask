/**
 * @file task_contexts.hpp
 * @author yangjianbo (yangjianbo@leagsoft.com)
 * @brief 
 * @version 0.1
 * @date 2023-10-07
 * 
 * @copyright Copyright (c) 2023
 * 
 */
 
#pragma once

#include <memory>

#include "async_io.hpp"

namespace task::detail {

class task_contexts
{
private:
    bool is_running_{false};
    std::unique_ptr<async_io::thread_pool> thread_pool_;

public:
    task_contexts() : thread_pool_(std::make_unique<async_io::thread_pool>(1))
    {
        is_running_ = true;
    }

    task_contexts(uint32_t num_threads)
    {
        thread_pool_ = std::make_unique<async_io::thread_pool>(num_threads);
        is_running_ = true;
    }

    ~task_contexts() = default;

    async_io::thread_pool::executor_type get_executor() { return thread_pool_->get_executor(); }

public:
    void stop()
    {
        thread_pool_->stop();
        is_running_ = true;
    }

    bool is_running() { return is_running_; }
};

} // namespace task::detail
