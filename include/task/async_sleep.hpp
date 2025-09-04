#pragma once

#include <chrono>
#include <system_error>

#include "detail/async_io.hpp"

namespace task {

inline void async_sleep_impl(async_io::any_completion_handler<void(std::error_code)> handler,
                      async_io::any_io_executor ex, std::chrono::nanoseconds duration)
{
    auto timer = std::make_shared<async_io::steady_timer>(ex, duration);
    timer->async_wait(async_io::consign(std::move(handler), timer));
}


template <typename CompletionToken>
auto async_sleep(async_io::any_io_executor ex, std::chrono::seconds duration,
                 CompletionToken &&token)
{
    return async_io::async_initiate<CompletionToken, void(std::error_code)>(
        async_sleep_impl, token, std::move(ex), duration);
}

template <typename CompletionToken>
auto async_msleep(async_io::any_io_executor ex, std::chrono::milliseconds duration,
                 CompletionToken &&token)
{
    return async_io::async_initiate<CompletionToken, void(std::error_code)>(
        async_sleep_impl, token, std::move(ex), duration);
}

} // namespace task

