/**
 * @file task_context.hpp
 * @author yangjianbo (yangjianbo@leagsoft.com)
 * @brief
 * @version 0.1
 * @date 2023-10-07
 *
 * @copyright Copyright (c) 2023
 *
 */
#pragma once

#include "async_io.hpp"

namespace task::detail {

class task_context
{
    using work_t = async_io::executor_work_guard<async_io::io_context::executor_type>;

public:
    task_context() = default;
    ~task_context() = default;

public:
    io_ctx_t &get_io_context() { return io_ctx_; }
    async_io::any_io_executor get_executor() { return io_ctx_.get_executor(); }

    void run() { io_ctx_.run(); }
    void stop() { io_ctx_.stop(); }

private:
    io_ctx_t io_ctx_{1};
    work_t work_{async_io::make_work_guard(io_ctx_)};

}; // namespace task::detail

} // namespace task::detail
