#pragma once

#include <memory>
#include <string_view>
#include <system_error>
#include <thread>

#include "task/error_code.hpp"
#include "task_context.hpp"
#include "thread_impl.hpp"

namespace task::detail {

template <typename Context>
class executor
{
private:
    struct data
    {
        bool is_running{false};
        Context io_ctx;
        std::thread thread;
    };

    std::unique_ptr<data> data_;

public:
    executor() : data_(std::make_unique<data>()){};
    ~executor() = default;

    io_ctx_t &get_io_context() { return data_->io_ctx.get_io_context(); }
    async_io::any_io_executor get_executor() { return data_->io_ctx.get_executor(); }

public:
    bool start()
    {
        try {
            data_->thread = std::thread([this]() -> void {
                data_->is_running = true;
                data_->io_ctx.run();
                data_->is_running = false;
            });
            return true;
        } catch (std::exception &e) {
            return false;
        }
    };

    bool start(const std::string &thread_name)
    {
        try {
            data_->thread = std::thread([this, thread_name]() -> void {
                set_thread_name(thread_name.c_str());
                data_->is_running = true;
                data_->io_ctx.run();
                data_->is_running = false;
            });
            return true;
        } catch (std::exception &e) {
            return false;
        }
    };

    bool start(std::error_code &ec, const std::string &thread_name)
    {
        ec.clear();

        try {
            data_->thread = std::thread([this, thread_name]() -> void {
                set_thread_name(thread_name.c_str());
                data_->is_running = true;
                data_->io_ctx.run();
                data_->is_running = false;
            });
            return true;
        } catch (std::exception &e) {
            task::error_code::set(ec, task::error_type::LIBTASK_ASYNC_EXECUTOR_START_FAILED);
            return false;
        }
    };

    bool start(std::error_code &ec, std::string_view thread_name)
    {
        ec.clear();

        try {
            data_->thread = std::thread([this, thread_name]() -> void {
                set_thread_name(thread_name.data());
                data_->is_running = true;
                data_->io_ctx.run();
                data_->is_running = false;
            });
            return true;
        } catch (std::exception &e) {
            task::error_code::set(ec, task::error_type::LIBTASK_ASYNC_EXECUTOR_START_FAILED);
            return false;
        }
    };

    void aync_start()
    {
        data_->is_running = true;
        data_->io_ctx.run();
        data_->is_running = false;
    };

    void stop()
    {
        try {
            data_->io_ctx.stop();
            if (data_->thread.joinable()) {
                data_->thread.join();
            }
        } catch (std::exception &e) {
            return;
        }
    }

    bool is_running() { return data_->is_running; }
};

} // namespace task::detail
