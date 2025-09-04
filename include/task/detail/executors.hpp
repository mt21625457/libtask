#pragma once

#include <memory>

#include "async_io.hpp"

namespace task::detail {

template <typename Context>
class executors
{
private:
    std::unique_ptr<Context> pool_;

public:
    executors() : pool_(std::make_unique<Context>()){};

    executors(uint32_t num_threads) : pool_(std::make_unique<Context>(num_threads)){};

    ~executors() = default;

    async_io::thread_pool::executor_type get_executor() { return pool_->get_executor(); }

public:
    void stop()
    {
        try {
            pool_.stop();
        } catch (std::exception &e) {
            return;
        }
    }

    bool is_running() { return pool_->is_running(); }
};

} // namespace task::detail
