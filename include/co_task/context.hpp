/**
 * @file context.hpp
 * @author yangjianbo (yangjianbo@leagsoft.com)
 * @brief Generic template-based task context system for parameter and result management
 * @version 0.1
 * @date 2023-09-11
 * 
 * @copyright Copyright (c) 2023
 */

#pragma once

#include <memory>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <future>
#include <chrono>
#include <type_traits>
#include <optional>
#include <exception>
#include <functional>

#include "error.hpp"
#include "scheduler.hpp"

namespace co_task {

// Forward declarations
template<typename Input, typename Output>
class task_context;

namespace detail {
    /**
     * @brief Internal state for task execution tracking
     */
    enum class task_execution_state : std::uint8_t {
        created = 0,    ///< Context created, no input set
        initialized,    ///< Input parameters set
        running,        ///< Task is executing
        completed,      ///< Task completed successfully
        failed,         ///< Task failed with error
        cancelled,      ///< Task was cancelled
        timeout         ///< Task timed out
    };

    /**
     * @brief Context error codes specific to task context
     */
    enum class context_error_code : int {
        success = 0,
        context_not_initialized = 1,
        context_already_initialized = 2,
        task_not_started = 3,
        task_already_completed = 4,
        result_not_available = 5,
        timeout_expired = 6,
        operation_cancelled = 7,
        invalid_state_transition = 8
    };

    /**
     * @brief Context error category implementation
     */
    class context_error_category : public std::error_category {
    public:
        const char* name() const noexcept override {
            return "co_task::context";
        }

        std::string message(int ev) const override {
            switch (static_cast<context_error_code>(ev)) {
                case context_error_code::success:
                    return "Success";
                case context_error_code::context_not_initialized:
                    return "Context not initialized with input";
                case context_error_code::context_already_initialized:
                    return "Context already initialized";
                case context_error_code::task_not_started:
                    return "Task has not been started";
                case context_error_code::task_already_completed:
                    return "Task has already completed";
                case context_error_code::result_not_available:
                    return "Result is not yet available";
                case context_error_code::timeout_expired:
                    return "Operation timed out";
                case context_error_code::operation_cancelled:
                    return "Operation was cancelled";
                case context_error_code::invalid_state_transition:
                    return "Invalid state transition";
                default:
                    return "Unknown context error";
            }
        }

        static const context_error_category& instance() {
            static context_error_category category;
            return category;
        }
    };

    // Error code creation for context errors
    inline std::error_code make_error_code(context_error_code e) {
        return std::error_code(static_cast<int>(e), context_error_category::instance());
    }

    /**
     * @brief RAII cancellation token for task operations
     */
    class cancellation_token {
    private:
        std::shared_ptr<std::atomic<bool>> cancelled_;

    public:
        cancellation_token() : cancelled_(std::make_shared<std::atomic<bool>>(false)) {}

        void cancel() {
            cancelled_->store(true);
        }

        bool is_cancelled() const {
            return cancelled_->load();
        }

        // Internal handle for sharing state
        std::shared_ptr<std::atomic<bool>> get_handle() const {
            return cancelled_;
        }
    };

} // namespace detail

/**
 * @brief Generic template-based task context for managing parameters and results
 * @tparam Input Input parameter type
 * @tparam Output Output result type
 */
template<typename Input, typename Output>
class task_context {
public:
    using input_type = Input;
    using output_type = Output;
    using state_type = detail::task_execution_state;

private:
    struct context_data {
        // State management
        std::atomic<state_type> execution_state{state_type::created};
        std::error_code error;
        
        // Input/output storage
        std::optional<Input> input;
        std::optional<Output> output;
        std::exception_ptr exception;
        
        // Thread synchronization
        mutable std::mutex data_mutex;
        std::condition_variable state_cv;
        
        // Cancellation support
        detail::cancellation_token cancellation;
        
        // Timing support
        std::chrono::steady_clock::time_point start_time;
        std::chrono::steady_clock::time_point end_time;
        
        context_data() = default;
        
        // Non-copyable but movable for efficiency
        context_data(const context_data&) = delete;
        context_data& operator=(const context_data&) = delete;
        context_data(context_data&&) = default;
        context_data& operator=(context_data&&) = default;
    };
    
    std::unique_ptr<context_data> data_;

public:
    /**
     * @brief Construct a new task context
     */
    task_context() : data_(std::make_unique<context_data>()) {}

    /**
     * @brief Destructor - ensures proper cleanup
     */
    ~task_context() {
        if (data_ && is_running()) {
            cancel();
        }
    }

    // Non-copyable but movable
    task_context(const task_context&) = delete;
    task_context& operator=(const task_context&) = delete;
    
    task_context(task_context&& other) noexcept 
        : data_(std::move(other.data_)) {}
    
    task_context& operator=(task_context&& other) noexcept {
        if (this != &other) {
            if (data_ && is_running()) {
                cancel();
            }
            data_ = std::move(other.data_);
        }
        return *this;
    }

    /**
     * @brief Set input parameters for the task
     * @param input_value The input value to set
     * @return result<void> Success or error
     */
    result<void> set_input(const Input& input_value) {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state != state_type::created) {
            return result<void>{detail::make_error_code(detail::context_error_code::context_already_initialized)};
        }
        
        try {
            data_->input = input_value;
            data_->execution_state.store(state_type::initialized);
            data_->state_cv.notify_all();
            return result<void>{};
        } catch (...) {
            data_->exception = std::current_exception();
            return result<void>{make_error_code(task_error_code::execution_failed)};
        }
    }

    /**
     * @brief Set input parameters (move version)
     */
    result<void> set_input(Input&& input_value) {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state != state_type::created) {
            return result<void>{detail::make_error_code(detail::context_error_code::context_already_initialized)};
        }
        
        try {
            data_->input = std::move(input_value);
            data_->execution_state.store(state_type::initialized);
            data_->state_cv.notify_all();
            return result<void>{};
        } catch (...) {
            data_->exception = std::current_exception();
            return result<void>{make_error_code(task_error_code::execution_failed)};
        }
    }

    /**
     * @brief Get input parameters
     * @return result<const Input&> The input value or error
     */
    result<Input> get_input() const {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state == state_type::created) {
            return result<Input>{detail::make_error_code(detail::context_error_code::context_not_initialized)};
        }
        
        if (!data_->input.has_value()) {
            return result<Input>{detail::make_error_code(detail::context_error_code::context_not_initialized)};
        }
        
        return result<Input>{data_->input.value()};
    }

    /**
     * @brief Set the task result
     * @param result_value The output result
     * @return result<void> Success or error
     */
    result<void> set_result(const Output& result_value) {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state != state_type::running) {
            return result<void>{detail::make_error_code(detail::context_error_code::invalid_state_transition)};
        }
        
        try {
            data_->output = result_value;
            data_->end_time = std::chrono::steady_clock::now();
            data_->execution_state.store(state_type::completed);
            data_->state_cv.notify_all();
            return result<void>{};
        } catch (...) {
            data_->exception = std::current_exception();
            data_->execution_state.store(state_type::failed);
            data_->state_cv.notify_all();
            return result<void>{make_error_code(task_error_code::execution_failed)};
        }
    }

    /**
     * @brief Set the task result (move version)
     */
    result<void> set_result(Output&& result_value) {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state != state_type::running) {
            return result<void>{detail::make_error_code(detail::context_error_code::invalid_state_transition)};
        }
        
        try {
            data_->output = std::move(result_value);
            data_->end_time = std::chrono::steady_clock::now();
            data_->execution_state.store(state_type::completed);
            data_->state_cv.notify_all();
            return result<void>{};
        } catch (...) {
            data_->exception = std::current_exception();
            data_->execution_state.store(state_type::failed);
            data_->state_cv.notify_all();
            return result<void>{make_error_code(task_error_code::execution_failed)};
        }
    }

    /**
     * @brief Get the task result (blocking)
     * @return result<Output> The result or error
     */
    result<Output> get_result() const {
        std::unique_lock<std::mutex> lock(data_->data_mutex);
        
        // Wait for completion
        data_->state_cv.wait(lock, [this]() {
            auto state = data_->execution_state.load();
            return state == state_type::completed || 
                   state == state_type::failed || 
                   state == state_type::cancelled ||
                   state == state_type::timeout;
        });
        
        return get_result_internal();
    }

    /**
     * @brief Get the task result with timeout
     * @param timeout Maximum time to wait
     * @return result<Output> The result or timeout error
     */
    template<typename Rep, typename Period>
    result<Output> get_result_for(const std::chrono::duration<Rep, Period>& timeout) const {
        std::unique_lock<std::mutex> lock(data_->data_mutex);
        
        bool completed = data_->state_cv.wait_for(lock, timeout, [this]() {
            auto state = data_->execution_state.load();
            return state == state_type::completed || 
                   state == state_type::failed || 
                   state == state_type::cancelled ||
                   state == state_type::timeout;
        });
        
        if (!completed) {
            return result<Output>{detail::make_error_code(detail::context_error_code::timeout_expired)};
        }
        
        return get_result_internal();
    }

    /**
     * @brief Get the task result asynchronously
     * @return std::future<result<Output>> Future for the result
     */
    std::future<result<Output>> get_result_async() const {
        return std::async(std::launch::async, [this]() {
            return get_result();
        });
    }

    /**
     * @brief Start task execution
     */
    result<void> start_execution() {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state != state_type::initialized) {
            return result<void>{detail::make_error_code(detail::context_error_code::context_not_initialized)};
        }
        
        data_->start_time = std::chrono::steady_clock::now();
        data_->execution_state.store(state_type::running);
        data_->state_cv.notify_all();
        return result<void>{};
    }

    /**
     * @brief Mark task as failed with error
     */
    result<void> set_error(const std::error_code& error) {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        data_->error = error;
        data_->end_time = std::chrono::steady_clock::now();
        data_->execution_state.store(state_type::failed);
        data_->state_cv.notify_all();
        return result<void>{};
    }

    /**
     * @brief Cancel the task
     */
    void cancel() {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        data_->cancellation.cancel();
        auto current_state = data_->execution_state.load();
        if (current_state == state_type::running || current_state == state_type::initialized) {
            data_->end_time = std::chrono::steady_clock::now();
            data_->execution_state.store(state_type::cancelled);
            data_->state_cv.notify_all();
        }
    }

    /**
     * @brief Check if task is cancelled
     */
    bool is_cancelled() const {
        return data_->cancellation.is_cancelled();
    }

    /**
     * @brief Get current execution state
     */
    state_type get_state() const {
        return data_->execution_state.load();
    }

    /**
     * @brief Check if task is running
     */
    bool is_running() const {
        return get_state() == state_type::running;
    }

    /**
     * @brief Check if task is completed (successfully or with error)
     */
    bool is_completed() const {
        auto state = get_state();
        return state == state_type::completed || 
               state == state_type::failed || 
               state == state_type::cancelled ||
               state == state_type::timeout;
    }

    /**
     * @brief Get execution duration
     */
    std::chrono::duration<double> get_execution_duration() const {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        if (data_->start_time == std::chrono::steady_clock::time_point{}) {
            return std::chrono::duration<double>::zero();
        }
        
        auto end = (data_->end_time == std::chrono::steady_clock::time_point{}) 
                   ? std::chrono::steady_clock::now() 
                   : data_->end_time;
        
        return end - data_->start_time;
    }

    /**
     * @brief Get cancellation token for external cancellation checking
     */
    detail::cancellation_token get_cancellation_token() const {
        return data_->cancellation;
    }

private:
    /**
     * @brief Internal result retrieval (assumes lock is held)
     */
    result<Output> get_result_internal() const {
        auto current_state = data_->execution_state.load();
        
        switch (current_state) {
            case state_type::completed:
                if (data_->output.has_value()) {
                    return result<Output>{data_->output.value()};
                }
                return result<Output>{detail::make_error_code(detail::context_error_code::result_not_available)};
                
            case state_type::failed:
                if (data_->error) {
                    return result<Output>{data_->error};
                }
                if (data_->exception) {
                    try {
                        std::rethrow_exception(data_->exception);
                    } catch (...) {
                        return result<Output>{make_error_code(task_error_code::coroutine_exception)};
                    }
                }
                return result<Output>{make_error_code(task_error_code::execution_failed)};
                
            case state_type::cancelled:
                return result<Output>{detail::make_error_code(detail::context_error_code::operation_cancelled)};
                
            case state_type::timeout:
                return result<Output>{detail::make_error_code(detail::context_error_code::timeout_expired)};
                
            default:
                return result<Output>{detail::make_error_code(detail::context_error_code::result_not_available)};
        }
    }
};

/**
 * @brief Specialization for void input type
 * @tparam Output Output result type
 */
template<typename Output>
class task_context<void, Output> {
public:
    using input_type = void;
    using output_type = Output;
    using state_type = detail::task_execution_state;

private:
    struct context_data {
        std::atomic<state_type> execution_state{state_type::initialized}; // void input means auto-initialized
        std::error_code error;
        std::optional<Output> output;
        std::exception_ptr exception;
        
        mutable std::mutex data_mutex;
        std::condition_variable state_cv;
        detail::cancellation_token cancellation;
        
        std::chrono::steady_clock::time_point start_time;
        std::chrono::steady_clock::time_point end_time;
    };
    
    std::unique_ptr<context_data> data_;

public:
    task_context() : data_(std::make_unique<context_data>()) {}
    
    ~task_context() {
        if (data_ && is_running()) {
            cancel();
        }
    }

    // Non-copyable but movable
    task_context(const task_context&) = delete;
    task_context& operator=(const task_context&) = delete;
    task_context(task_context&& other) noexcept : data_(std::move(other.data_)) {}
    task_context& operator=(task_context&& other) noexcept {
        if (this != &other) {
            if (data_ && is_running()) {
                cancel();
            }
            data_ = std::move(other.data_);
        }
        return *this;
    }

    // No input methods needed for void input

    result<void> set_result(const Output& result_value) {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state != state_type::running) {
            return result<void>{detail::make_error_code(detail::context_error_code::invalid_state_transition)};
        }
        
        try {
            data_->output = result_value;
            data_->end_time = std::chrono::steady_clock::now();
            data_->execution_state.store(state_type::completed);
            data_->state_cv.notify_all();
            return result<void>{};
        } catch (...) {
            data_->exception = std::current_exception();
            data_->execution_state.store(state_type::failed);
            data_->state_cv.notify_all();
            return result<void>{make_error_code(task_error_code::execution_failed)};
        }
    }

    result<void> set_result(Output&& result_value) {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state != state_type::running) {
            return result<void>{detail::make_error_code(detail::context_error_code::invalid_state_transition)};
        }
        
        try {
            data_->output = std::move(result_value);
            data_->end_time = std::chrono::steady_clock::now();
            data_->execution_state.store(state_type::completed);
            data_->state_cv.notify_all();
            return result<void>{};
        } catch (...) {
            data_->exception = std::current_exception();
            data_->execution_state.store(state_type::failed);
            data_->state_cv.notify_all();
            return result<void>{make_error_code(task_error_code::execution_failed)};
        }
    }

    result<Output> get_result() const {
        std::unique_lock<std::mutex> lock(data_->data_mutex);
        
        data_->state_cv.wait(lock, [this]() {
            auto state = data_->execution_state.load();
            return state == state_type::completed || 
                   state == state_type::failed || 
                   state == state_type::cancelled ||
                   state == state_type::timeout;
        });
        
        return get_result_internal();
    }

    template<typename Rep, typename Period>
    result<Output> get_result_for(const std::chrono::duration<Rep, Period>& timeout) const {
        std::unique_lock<std::mutex> lock(data_->data_mutex);
        
        bool completed = data_->state_cv.wait_for(lock, timeout, [this]() {
            auto state = data_->execution_state.load();
            return state == state_type::completed || 
                   state == state_type::failed || 
                   state == state_type::cancelled ||
                   state == state_type::timeout;
        });
        
        if (!completed) {
            return result<Output>{detail::make_error_code(detail::context_error_code::timeout_expired)};
        }
        
        return get_result_internal();
    }

    std::future<result<Output>> get_result_async() const {
        return std::async(std::launch::async, [this]() {
            return get_result();
        });
    }

    result<void> start_execution() {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state != state_type::initialized) {
            return result<void>{detail::make_error_code(detail::context_error_code::invalid_state_transition)};
        }
        
        data_->start_time = std::chrono::steady_clock::now();
        data_->execution_state.store(state_type::running);
        data_->state_cv.notify_all();
        return result<void>{};
    }

    result<void> set_error(const std::error_code& error) {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        data_->error = error;
        data_->end_time = std::chrono::steady_clock::now();
        data_->execution_state.store(state_type::failed);
        data_->state_cv.notify_all();
        return result<void>{};
    }

    void cancel() {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        data_->cancellation.cancel();
        auto current_state = data_->execution_state.load();
        if (current_state == state_type::running || current_state == state_type::initialized) {
            data_->end_time = std::chrono::steady_clock::now();
            data_->execution_state.store(state_type::cancelled);
            data_->state_cv.notify_all();
        }
    }

    bool is_cancelled() const { return data_->cancellation.is_cancelled(); }
    state_type get_state() const { return data_->execution_state.load(); }
    bool is_running() const { return get_state() == state_type::running; }
    bool is_completed() const {
        auto state = get_state();
        return state == state_type::completed || 
               state == state_type::failed || 
               state == state_type::cancelled ||
               state == state_type::timeout;
    }

    std::chrono::duration<double> get_execution_duration() const {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        if (data_->start_time == std::chrono::steady_clock::time_point{}) {
            return std::chrono::duration<double>::zero();
        }
        
        auto end = (data_->end_time == std::chrono::steady_clock::time_point{}) 
                   ? std::chrono::steady_clock::now() 
                   : data_->end_time;
        
        return end - data_->start_time;
    }

    detail::cancellation_token get_cancellation_token() const {
        return data_->cancellation;
    }

private:
    result<Output> get_result_internal() const {
        auto current_state = data_->execution_state.load();
        
        switch (current_state) {
            case state_type::completed:
                if (data_->output.has_value()) {
                    return result<Output>{data_->output.value()};
                }
                return result<Output>{detail::make_error_code(detail::context_error_code::result_not_available)};
                
            case state_type::failed:
                if (data_->error) {
                    return result<Output>{data_->error};
                }
                if (data_->exception) {
                    try {
                        std::rethrow_exception(data_->exception);
                    } catch (...) {
                        return result<Output>{make_error_code(task_error_code::coroutine_exception)};
                    }
                }
                return result<Output>{make_error_code(task_error_code::execution_failed)};
                
            case state_type::cancelled:
                return result<Output>{detail::make_error_code(detail::context_error_code::operation_cancelled)};
                
            case state_type::timeout:
                return result<Output>{detail::make_error_code(detail::context_error_code::timeout_expired)};
                
            default:
                return result<Output>{detail::make_error_code(detail::context_error_code::result_not_available)};
        }
    }
};

/**
 * @brief Specialization for void output type
 * @tparam Input Input parameter type
 */
template<typename Input>
class task_context<Input, void> {
public:
    using input_type = Input;
    using output_type = void;
    using state_type = detail::task_execution_state;

private:
    struct context_data {
        std::atomic<state_type> execution_state{state_type::created};
        std::error_code error;
        std::optional<Input> input;
        std::exception_ptr exception;
        
        mutable std::mutex data_mutex;
        std::condition_variable state_cv;
        detail::cancellation_token cancellation;
        
        std::chrono::steady_clock::time_point start_time;
        std::chrono::steady_clock::time_point end_time;
    };
    
    std::unique_ptr<context_data> data_;

public:
    task_context() : data_(std::make_unique<context_data>()) {}
    
    ~task_context() {
        if (data_ && is_running()) {
            cancel();
        }
    }

    // Non-copyable but movable
    task_context(const task_context&) = delete;
    task_context& operator=(const task_context&) = delete;
    task_context(task_context&& other) noexcept : data_(std::move(other.data_)) {}
    task_context& operator=(task_context&& other) noexcept {
        if (this != &other) {
            if (data_ && is_running()) {
                cancel();
            }
            data_ = std::move(other.data_);
        }
        return *this;
    }

    result<void> set_input(const Input& input_value) {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state != state_type::created) {
            return result<void>{detail::make_error_code(detail::context_error_code::context_already_initialized)};
        }
        
        try {
            data_->input = input_value;
            data_->execution_state.store(state_type::initialized);
            data_->state_cv.notify_all();
            return result<void>{};
        } catch (...) {
            data_->exception = std::current_exception();
            return result<void>{make_error_code(task_error_code::execution_failed)};
        }
    }

    result<void> set_input(Input&& input_value) {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state != state_type::created) {
            return result<void>{detail::make_error_code(detail::context_error_code::context_already_initialized)};
        }
        
        try {
            data_->input = std::move(input_value);
            data_->execution_state.store(state_type::initialized);
            data_->state_cv.notify_all();
            return result<void>{};
        } catch (...) {
            data_->exception = std::current_exception();
            return result<void>{make_error_code(task_error_code::execution_failed)};
        }
    }

    result<Input> get_input() const {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state == state_type::created) {
            return result<Input>{detail::make_error_code(detail::context_error_code::context_not_initialized)};
        }
        
        if (!data_->input.has_value()) {
            return result<Input>{detail::make_error_code(detail::context_error_code::context_not_initialized)};
        }
        
        return result<Input>{data_->input.value()};
    }

    // No set_result methods needed for void output, just mark as completed
    result<void> set_completed() {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state != state_type::running) {
            return result<void>{detail::make_error_code(detail::context_error_code::invalid_state_transition)};
        }
        
        data_->end_time = std::chrono::steady_clock::now();
        data_->execution_state.store(state_type::completed);
        data_->state_cv.notify_all();
        return result<void>{};
    }

    result<void> get_result() const {
        std::unique_lock<std::mutex> lock(data_->data_mutex);
        
        data_->state_cv.wait(lock, [this]() {
            auto state = data_->execution_state.load();
            return state == state_type::completed || 
                   state == state_type::failed || 
                   state == state_type::cancelled ||
                   state == state_type::timeout;
        });
        
        return get_result_internal();
    }

    template<typename Rep, typename Period>
    result<void> get_result_for(const std::chrono::duration<Rep, Period>& timeout) const {
        std::unique_lock<std::mutex> lock(data_->data_mutex);
        
        bool completed = data_->state_cv.wait_for(lock, timeout, [this]() {
            auto state = data_->execution_state.load();
            return state == state_type::completed || 
                   state == state_type::failed || 
                   state == state_type::cancelled ||
                   state == state_type::timeout;
        });
        
        if (!completed) {
            return result<void>{detail::make_error_code(detail::context_error_code::timeout_expired)};
        }
        
        return get_result_internal();
    }

    std::future<result<void>> get_result_async() const {
        return std::async(std::launch::async, [this]() {
            return get_result();
        });
    }

    result<void> start_execution() {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state != state_type::initialized) {
            return result<void>{detail::make_error_code(detail::context_error_code::context_not_initialized)};
        }
        
        data_->start_time = std::chrono::steady_clock::now();
        data_->execution_state.store(state_type::running);
        data_->state_cv.notify_all();
        return result<void>{};
    }

    result<void> set_error(const std::error_code& error) {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        data_->error = error;
        data_->end_time = std::chrono::steady_clock::now();
        data_->execution_state.store(state_type::failed);
        data_->state_cv.notify_all();
        return result<void>{};
    }

    void cancel() {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        data_->cancellation.cancel();
        auto current_state = data_->execution_state.load();
        if (current_state == state_type::running || current_state == state_type::initialized) {
            data_->end_time = std::chrono::steady_clock::now();
            data_->execution_state.store(state_type::cancelled);
            data_->state_cv.notify_all();
        }
    }

    bool is_cancelled() const { return data_->cancellation.is_cancelled(); }
    state_type get_state() const { return data_->execution_state.load(); }
    bool is_running() const { return get_state() == state_type::running; }
    bool is_completed() const {
        auto state = get_state();
        return state == state_type::completed || 
               state == state_type::failed || 
               state == state_type::cancelled ||
               state == state_type::timeout;
    }

    std::chrono::duration<double> get_execution_duration() const {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        if (data_->start_time == std::chrono::steady_clock::time_point{}) {
            return std::chrono::duration<double>::zero();
        }
        
        auto end = (data_->end_time == std::chrono::steady_clock::time_point{}) 
                   ? std::chrono::steady_clock::now() 
                   : data_->end_time;
        
        return end - data_->start_time;
    }

    detail::cancellation_token get_cancellation_token() const {
        return data_->cancellation;
    }

private:
    result<void> get_result_internal() const {
        auto current_state = data_->execution_state.load();
        
        switch (current_state) {
            case state_type::completed:
                return result<void>{};
                
            case state_type::failed:
                if (data_->error) {
                    return result<void>{data_->error};
                }
                if (data_->exception) {
                    try {
                        std::rethrow_exception(data_->exception);
                    } catch (...) {
                        return result<void>{make_error_code(task_error_code::coroutine_exception)};
                    }
                }
                return result<void>{make_error_code(task_error_code::execution_failed)};
                
            case state_type::cancelled:
                return result<void>{detail::make_error_code(detail::context_error_code::operation_cancelled)};
                
            case state_type::timeout:
                return result<void>{detail::make_error_code(detail::context_error_code::timeout_expired)};
                
            default:
                return result<void>{detail::make_error_code(detail::context_error_code::result_not_available)};
        }
    }
};

/**
 * @brief Specialization for both void input and void output
 */
template<>
class task_context<void, void> {
public:
    using input_type = void;
    using output_type = void;
    using state_type = detail::task_execution_state;

private:
    struct context_data {
        std::atomic<state_type> execution_state{state_type::initialized}; // auto-initialized for void input
        std::error_code error;
        std::exception_ptr exception;
        
        mutable std::mutex data_mutex;
        std::condition_variable state_cv;
        detail::cancellation_token cancellation;
        
        std::chrono::steady_clock::time_point start_time;
        std::chrono::steady_clock::time_point end_time;
    };
    
    std::unique_ptr<context_data> data_;

public:
    task_context() : data_(std::make_unique<context_data>()) {}
    
    ~task_context() {
        if (data_ && is_running()) {
            cancel();
        }
    }

    // Non-copyable but movable
    task_context(const task_context&) = delete;
    task_context& operator=(const task_context&) = delete;
    task_context(task_context&& other) noexcept : data_(std::move(other.data_)) {}
    task_context& operator=(task_context&& other) noexcept {
        if (this != &other) {
            if (data_ && is_running()) {
                cancel();
            }
            data_ = std::move(other.data_);
        }
        return *this;
    }

    // No input/output methods needed for void types
    
    result<void> set_completed() {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state != state_type::running) {
            return result<void>{detail::make_error_code(detail::context_error_code::invalid_state_transition)};
        }
        
        data_->end_time = std::chrono::steady_clock::now();
        data_->execution_state.store(state_type::completed);
        data_->state_cv.notify_all();
        return result<void>{};
    }

    result<void> get_result() const {
        std::unique_lock<std::mutex> lock(data_->data_mutex);
        
        data_->state_cv.wait(lock, [this]() {
            auto state = data_->execution_state.load();
            return state == state_type::completed || 
                   state == state_type::failed || 
                   state == state_type::cancelled ||
                   state == state_type::timeout;
        });
        
        return get_result_internal();
    }

    template<typename Rep, typename Period>
    result<void> get_result_for(const std::chrono::duration<Rep, Period>& timeout) const {
        std::unique_lock<std::mutex> lock(data_->data_mutex);
        
        bool completed = data_->state_cv.wait_for(lock, timeout, [this]() {
            auto state = data_->execution_state.load();
            return state == state_type::completed || 
                   state == state_type::failed || 
                   state == state_type::cancelled ||
                   state == state_type::timeout;
        });
        
        if (!completed) {
            return result<void>{detail::make_error_code(detail::context_error_code::timeout_expired)};
        }
        
        return get_result_internal();
    }

    std::future<result<void>> get_result_async() const {
        return std::async(std::launch::async, [this]() {
            return get_result();
        });
    }

    result<void> start_execution() {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        auto current_state = data_->execution_state.load();
        if (current_state != state_type::initialized) {
            return result<void>{detail::make_error_code(detail::context_error_code::invalid_state_transition)};
        }
        
        data_->start_time = std::chrono::steady_clock::now();
        data_->execution_state.store(state_type::running);
        data_->state_cv.notify_all();
        return result<void>{};
    }

    result<void> set_error(const std::error_code& error) {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        data_->error = error;
        data_->end_time = std::chrono::steady_clock::now();
        data_->execution_state.store(state_type::failed);
        data_->state_cv.notify_all();
        return result<void>{};
    }

    void cancel() {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        data_->cancellation.cancel();
        auto current_state = data_->execution_state.load();
        if (current_state == state_type::running || current_state == state_type::initialized) {
            data_->end_time = std::chrono::steady_clock::now();
            data_->execution_state.store(state_type::cancelled);
            data_->state_cv.notify_all();
        }
    }

    bool is_cancelled() const { return data_->cancellation.is_cancelled(); }
    state_type get_state() const { return data_->execution_state.load(); }
    bool is_running() const { return get_state() == state_type::running; }
    bool is_completed() const {
        auto state = get_state();
        return state == state_type::completed || 
               state == state_type::failed || 
               state == state_type::cancelled ||
               state == state_type::timeout;
    }

    std::chrono::duration<double> get_execution_duration() const {
        std::lock_guard<std::mutex> lock(data_->data_mutex);
        
        if (data_->start_time == std::chrono::steady_clock::time_point{}) {
            return std::chrono::duration<double>::zero();
        }
        
        auto end = (data_->end_time == std::chrono::steady_clock::time_point{}) 
                   ? std::chrono::steady_clock::now() 
                   : data_->end_time;
        
        return end - data_->start_time;
    }

    detail::cancellation_token get_cancellation_token() const {
        return data_->cancellation;
    }

private:
    result<void> get_result_internal() const {
        auto current_state = data_->execution_state.load();
        
        switch (current_state) {
            case state_type::completed:
                return result<void>{};
                
            case state_type::failed:
                if (data_->error) {
                    return result<void>{data_->error};
                }
                if (data_->exception) {
                    try {
                        std::rethrow_exception(data_->exception);
                    } catch (...) {
                        return result<void>{make_error_code(task_error_code::coroutine_exception)};
                    }
                }
                return result<void>{make_error_code(task_error_code::execution_failed)};
                
            case state_type::cancelled:
                return result<void>{detail::make_error_code(detail::context_error_code::operation_cancelled)};
                
            case state_type::timeout:
                return result<void>{detail::make_error_code(detail::context_error_code::timeout_expired)};
                
            default:
                return result<void>{detail::make_error_code(detail::context_error_code::result_not_available)};
        }
    }
};

// Convenience factory functions and utilities
namespace detail {
    
    /**
     * @brief RAII helper for automatic task context lifecycle management
     */
    template<typename Input, typename Output>
    class scoped_task_context {
    private:
        task_context<Input, Output>& context_;
        std::function<void()> cleanup_;

    public:
        explicit scoped_task_context(task_context<Input, Output>& ctx, std::function<void()> cleanup = nullptr)
            : context_(ctx), cleanup_(std::move(cleanup)) {}
            
        ~scoped_task_context() {
            if (context_.is_running()) {
                context_.cancel();
            }
            if (cleanup_) {
                cleanup_();
            }
        }
        
        task_context<Input, Output>& get() { return context_; }
        const task_context<Input, Output>& get() const { return context_; }
    };
    
} // namespace detail

/**
 * @brief Factory function to create a task context
 * @tparam Input Input type
 * @tparam Output Output type
 * @return task_context<Input, Output>
 */
template<typename Input, typename Output>
task_context<Input, Output> make_task_context() {
    return task_context<Input, Output>{};
}

/**
 * @brief Factory function to create a void input task context
 * @tparam Output Output type
 * @return task_context<void, Output>
 */
template<typename Output>
task_context<void, Output> make_void_input_context() {
    return task_context<void, Output>{};
}

/**
 * @brief Factory function to create a void output task context
 * @tparam Input Input type
 * @return task_context<Input, void>
 */
template<typename Input>
task_context<Input, void> make_void_output_context() {
    return task_context<Input, void>{};
}

/**
 * @brief Factory function to create a void input/output task context
 * @return task_context<void, void>
 */
inline task_context<void, void> make_void_context() {
    return task_context<void, void>{};
}

} // namespace co_task

// Enable error_code conversions in std namespace
namespace std {
    template<>
    struct is_error_code_enum<co_task::detail::context_error_code> : true_type {};
}