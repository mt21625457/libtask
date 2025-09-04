/**
 * @file scheduler.hpp
 * @author yangjianbo (yangjianbo@leagsoft.com)
 * @brief ASIO-based core scheduler for co_task framework
 * @version 0.1
 * @date 2023-09-11
 * 
 * @copyright Copyright (c) 2023
 */

#pragma once

#include <memory>
#include <thread>
#include <vector>
#include <mutex>
#include <functional>
#include <queue>
#include <atomic>
#include <string>
#include <future>
#include <condition_variable>
#include <cstdint>

#include "task/detail/async_io.hpp"
#include "detail/executor_types.hpp"
#include "error.hpp"

namespace co_task {

/**
 * @brief Priority-aware work item for scheduler
 */
template<typename F>
struct prioritized_work {
    F work;
    priority prio;
    std::uint64_t sequence; // For FIFO ordering within same priority
    
    prioritized_work(F&& f, priority p, std::uint64_t seq)
        : work(std::forward<F>(f)), prio(p), sequence(seq) {}
    
    // Higher priority values and lower sequence numbers have higher priority
    bool operator<(const prioritized_work& other) const {
        if (prio != other.prio) {
            return prio < other.prio; // Lower enum value = higher priority in queue
        }
        return sequence > other.sequence; // Earlier sequence = higher priority
    }
};

/**
 * @brief ASIO-based scheduler with priority support
 */
class scheduler {
private:
    struct impl_data {
        task::io_ctx_t io_context;
        std::vector<std::thread> worker_threads;
        std::atomic<bool> running{false};
        std::atomic<std::uint64_t> work_sequence{0};
        executor_config config;
        
        // Priority queue for work items
        std::priority_queue<prioritized_work<std::function<void()>>> work_queue;
        std::mutex queue_mutex;
        std::condition_variable queue_cv;
        
        // Work guard to keep io_context alive
        using work_guard_t = task::async_io::executor_work_guard<task::async_io::io_context::executor_type>;
        std::unique_ptr<work_guard_t> work_guard;
        
        impl_data(const executor_config& cfg) : config(cfg) {
            work_guard = std::make_unique<work_guard_t>(task::async_io::make_work_guard(io_context));
        }
    };
    
    std::unique_ptr<impl_data> impl_;

public:
    /**
     * @brief Construct scheduler with configuration
     */
    explicit scheduler(const executor_config& config = executor_config{})
        : impl_(std::make_unique<impl_data>(config)) {}
    
    /**
     * @brief Destructor - stops scheduler if running
     */
    ~scheduler() {
        if (impl_ && impl_->running) {
            stop();
        }
    }
    
    // Non-copyable and non-movable for thread safety
    scheduler(const scheduler&) = delete;
    scheduler& operator=(const scheduler&) = delete;
    scheduler(scheduler&&) = delete;
    scheduler& operator=(scheduler&&) = delete;

    /**
     * @brief Start the scheduler
     * @return true on success, false on failure
     */
    bool start() {
        std::error_code ec;
        return start(ec);
    }
    
    /**
     * @brief Start the scheduler with error code
     * @param ec Error code to set on failure
     * @return true on success, false on failure
     */
    bool start(std::error_code& ec) {
        ec.clear();
        
        if (impl_->running.exchange(true)) {
            ec = make_error_code(scheduler_error_code::scheduler_already_running);
            return false;
        }
        
        // Validate configuration
        if (impl_->config.thread_count == 0) {
            impl_->running = false;
            ec = make_error_code(scheduler_error_code::invalid_thread_count);
            return false;
        }
        
        if (impl_->config.thread_count > 1024) { // Reasonable upper limit
            impl_->running = false;
            ec = make_error_code(scheduler_error_code::invalid_configuration);
            return false;
        }
        
        try {
            // Create worker threads based on configuration
            impl_->worker_threads.reserve(impl_->config.thread_count);
            
            for (std::uint32_t i = 0; i < impl_->config.thread_count; ++i) {
                try {
                    impl_->worker_threads.emplace_back([this, i]() {
                        worker_thread_func(i);
                    });
                } catch (const std::system_error& e) {
                    // Clean up any threads that were created
                    impl_->running = false;
                    stop_threads_internal();
                    ec = make_error_code(scheduler_error_code::thread_creation_failed);
                    return false;
                } catch (...) {
                    // Unknown exception during thread creation
                    impl_->running = false;
                    stop_threads_internal();
                    ec = make_error_code(scheduler_error_code::thread_creation_failed);
                    return false;
                }
            }
            
            return true;
        } catch (const std::bad_alloc&) {
            impl_->running = false;
            ec = make_error_code(scheduler_error_code::memory_allocation_failed);
            return false;
        } catch (...) {
            impl_->running = false;
            ec = make_error_code(scheduler_error_code::invalid_configuration);
            return false;
        }
    }
    
    /**
     * @brief Start the scheduler returning a result
     * @return result<void> with success or error
     */
    result<void> try_start() {
        std::error_code ec;
        if (start(ec)) {
            return result<void>{};
        }
        return result<void>{ec};
    }
    
    /**
     * @brief Stop the scheduler
     */
    void stop() {
        if (!impl_->running.exchange(false)) {
            return; // Already stopped
        }
        
        // Reset work guard to allow io_context to finish
        impl_->work_guard.reset();
        
        // Stop io_context
        impl_->io_context.stop();
        
        // Notify all worker threads
        {
            std::lock_guard<std::mutex> lock(impl_->queue_mutex);
        }
        impl_->queue_cv.notify_all();
        
        // Join all worker threads
        for (auto& thread : impl_->worker_threads) {
            if (thread.joinable()) {
                thread.join();
            }
        }
        impl_->worker_threads.clear();
    }
    
    /**
     * @brief Check if scheduler is running
     */
    bool is_running() const {
        return impl_->running.load();
    }
    
    /**
     * @brief Post work to the scheduler with default priority
     */
    template<typename F>
    void post(F&& work) {
        post(std::forward<F>(work), priority::normal);
    }
    
    /**
     * @brief Post work to the scheduler with specified priority
     */
    template<typename F>
    void post(F&& work, priority prio) {
        std::error_code ec;
        post(std::forward<F>(work), prio, ec);
    }
    
    /**
     * @brief Post work to the scheduler with error handling
     */
    template<typename F>
    bool post(F&& work, std::error_code& ec) {
        return post(std::forward<F>(work), priority::normal, ec);
    }
    
    /**
     * @brief Post work to the scheduler with priority and error handling
     */
    template<typename F>
    bool post(F&& work, priority prio, std::error_code& ec) {
        ec.clear();
        
        if (!impl_->running.load()) {
            ec = make_error_code(scheduler_error_code::scheduler_not_running);
            return false;
        }
        
        try {
            std::uint64_t seq = impl_->work_sequence.fetch_add(1);
            
            {
                std::lock_guard<std::mutex> lock(impl_->queue_mutex);
                // Check if queue is too full (optional limit)
                constexpr size_t MAX_QUEUE_SIZE = 10000;
                if (impl_->work_queue.size() >= MAX_QUEUE_SIZE) {
                    ec = make_error_code(scheduler_error_code::work_queue_full);
                    return false;
                }
                impl_->work_queue.emplace(std::forward<F>(work), prio, seq);
            }
            impl_->queue_cv.notify_one();
            return true;
        } catch (const std::bad_alloc&) {
            ec = make_error_code(scheduler_error_code::memory_allocation_failed);
            return false;
        } catch (...) {
            ec = make_error_code(scheduler_error_code::execution_failed);
            return false;
        }
    }
    
    /**
     * @brief Post work returning a result
     */
    template<typename F>
    result<void> try_post(F&& work, priority prio = priority::normal) {
        std::error_code ec;
        if (post(std::forward<F>(work), prio, ec)) {
            return result<void>{};
        }
        return result<void>{ec};
    }
    
    /**
     * @brief Get the underlying ASIO executor
     */
    task::async_io::any_io_executor get_executor() {
        return impl_->io_context.get_executor();
    }
    
    /**
     * @brief Get the underlying io_context
     */
    task::io_ctx_t& get_io_context() {
        return impl_->io_context;
    }
    
    /**
     * @brief Get scheduler configuration
     */
    const executor_config& get_config() const {
        return impl_->config;
    }
    
private:
    /**
     * @brief Internal method to stop threads without setting running flag
     */
    void stop_threads_internal() {
        // Reset work guard to allow io_context to finish
        impl_->work_guard.reset();
        
        // Stop io_context
        impl_->io_context.stop();
        
        // Notify all worker threads
        {
            std::lock_guard<std::mutex> lock(impl_->queue_mutex);
        }
        impl_->queue_cv.notify_all();
        
        // Join all worker threads
        for (auto& thread : impl_->worker_threads) {
            if (thread.joinable()) {
                thread.join();
            }
        }
        impl_->worker_threads.clear();
    }

    /**
     * @brief Worker thread function
     */
    void worker_thread_func(std::uint32_t thread_id) {
        std::string thread_name = impl_->config.name + "_" + std::to_string(thread_id);
        
        // Set thread name if possible (implementation depends on platform)
        // This is a simplified version - full implementation would use platform-specific APIs
        
        while (impl_->running.load()) {
            try {
                // Process priority queue first
                std::function<void()> work;
                {
                    std::unique_lock<std::mutex> lock(impl_->queue_mutex);
                    impl_->queue_cv.wait(lock, [this] {
                        return !impl_->work_queue.empty() || !impl_->running.load();
                    });
                    
                    if (!impl_->running.load()) {
                        break;
                    }
                    
                    if (!impl_->work_queue.empty()) {
                        work = std::move(impl_->work_queue.top().work);
                        impl_->work_queue.pop();
                    }
                }
                
                if (work) {
                    work();
                    continue;
                }
                
                // Run io_context for ASIO work
                impl_->io_context.run_one();
                
            } catch (const std::exception& e) {
                // Log error in production code
                // For now, continue running
            } catch (...) {
                // Unknown exception, continue running
            }
        }
    }
};

/**
 * @brief Create a scheduler with default configuration
 * @return Unique pointer to scheduler
 */
inline std::unique_ptr<scheduler> create_scheduler() {
    return std::make_unique<scheduler>();
}

/**
 * @brief Create a scheduler with specified configuration
 * @param config Executor configuration
 * @return Unique pointer to scheduler
 */
inline std::unique_ptr<scheduler> create_scheduler(const executor_config& config) {
    return std::make_unique<scheduler>(config);
}

/**
 * @brief Create a scheduler with executor type
 * @param type Executor type
 * @return Unique pointer to scheduler  
 */
inline std::unique_ptr<scheduler> create_scheduler(executor_type type) {
    return std::make_unique<scheduler>(executor_config{type});
}

/**
 * @brief Create a scheduler with executor type and thread count
 * @param type Executor type
 * @param thread_count Number of worker threads
 * @return Unique pointer to scheduler
 */
inline std::unique_ptr<scheduler> create_scheduler(executor_type type, std::uint32_t thread_count) {
    return std::make_unique<scheduler>(executor_config{type, priority::normal, thread_count});
}

} // namespace co_task