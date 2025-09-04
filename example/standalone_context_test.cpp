#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <vector>
#include <atomic>
#include <cassert>

// Create a minimal context implementation that doesn't depend on scheduler or ASIO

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
#include <system_error>

// Minimal error handling for standalone test
namespace co_task {
    namespace detail {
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

        enum class task_execution_state : std::uint8_t {
            created = 0,
            initialized,
            running,
            completed,
            failed,
            cancelled,
            timeout
        };

        class context_error_category : public std::error_category {
        public:
            const char* name() const noexcept override { return "co_task::context"; }
            std::string message(int ev) const override {
                switch (static_cast<context_error_code>(ev)) {
                    case context_error_code::success: return "Success";
                    case context_error_code::timeout_expired: return "Operation timed out";
                    case context_error_code::operation_cancelled: return "Operation was cancelled";
                    default: return "Context error";
                }
            }
            static const context_error_category& instance() {
                static context_error_category category;
                return category;
            }
        };

        inline std::error_code make_error_code(context_error_code e) {
            return std::error_code(static_cast<int>(e), context_error_category::instance());
        }

        class cancellation_token {
        private:
            std::shared_ptr<std::atomic<bool>> cancelled_;
        public:
            cancellation_token() : cancelled_(std::make_shared<std::atomic<bool>>(false)) {}
            void cancel() { cancelled_->store(true); }
            bool is_cancelled() const { return cancelled_->load(); }
        };
    }

    template<typename T>
    class result {
    private:
        union {
            T value_;
            std::error_code error_;
        };
        bool has_value_;

    public:
        result() : has_value_(false) { new(&error_) std::error_code(); }
        result(const T& value) : has_value_(true) { new(&value_) T(value); }
        result(T&& value) : has_value_(true) { new(&value_) T(std::move(value)); }
        result(const std::error_code& error) : has_value_(false) { new(&error_) std::error_code(error); }

        ~result() {
            if (has_value_) {
                value_.~T();
            } else {
                error_.~error_code();
            }
        }

        bool has_value() const noexcept { return has_value_; }
        const T& value() const& { return value_; }
        T&& value() && { return std::move(value_); }
        const std::error_code& error() const& { return error_; }
    };

    template<>
    class result<void> {
    private:
        std::error_code error_;
        bool has_value_;
    public:
        result() : has_value_(true) {}
        result(const std::error_code& error) : error_(error), has_value_(!error) {}
        bool has_value() const noexcept { return has_value_; }
        const std::error_code& error() const& { return error_; }
    };

    // Simplified task_context implementation for testing
    template<typename Input, typename Output>
    class task_context {
    public:
        using input_type = Input;
        using output_type = Output;
        using state_type = detail::task_execution_state;

    private:
        struct context_data {
            std::atomic<state_type> execution_state{state_type::created};
            std::error_code error;
            std::optional<Input> input;
            std::optional<Output> output;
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
            if (data_->execution_state.load() != state_type::created) {
                return result<void>{detail::make_error_code(detail::context_error_code::context_already_initialized)};
            }
            data_->input = input_value;
            data_->execution_state.store(state_type::initialized);
            data_->state_cv.notify_all();
            return result<void>{};
        }

        result<Input> get_input() const {
            std::lock_guard<std::mutex> lock(data_->data_mutex);
            if (!data_->input.has_value()) {
                return result<Input>{detail::make_error_code(detail::context_error_code::context_not_initialized)};
            }
            return result<Input>{data_->input.value()};
        }

        result<void> set_result(const Output& result_value) {
            std::lock_guard<std::mutex> lock(data_->data_mutex);
            if (data_->execution_state.load() != state_type::running) {
                return result<void>{detail::make_error_code(detail::context_error_code::invalid_state_transition)};
            }
            data_->output = result_value;
            data_->end_time = std::chrono::steady_clock::now();
            data_->execution_state.store(state_type::completed);
            data_->state_cv.notify_all();
            return result<void>{};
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
            
            auto current_state = data_->execution_state.load();
            if (current_state == state_type::completed && data_->output.has_value()) {
                return result<Output>{data_->output.value()};
            }
            return result<Output>{detail::make_error_code(detail::context_error_code::result_not_available)};
        }

        result<void> start_execution() {
            std::lock_guard<std::mutex> lock(data_->data_mutex);
            if (data_->execution_state.load() != state_type::initialized) {
                return result<void>{detail::make_error_code(detail::context_error_code::context_not_initialized)};
            }
            data_->start_time = std::chrono::steady_clock::now();
            data_->execution_state.store(state_type::running);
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
    };

    // Void input specialization
    template<typename Output>
    class task_context<void, Output> {
    public:
        using input_type = void;
        using output_type = Output;
        using state_type = detail::task_execution_state;

    private:
        struct context_data {
            std::atomic<state_type> execution_state{state_type::initialized}; // auto-initialized
            std::optional<Output> output;
            mutable std::mutex data_mutex;
            std::condition_variable state_cv;
            detail::cancellation_token cancellation;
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
                if (data_ && is_running()) { cancel(); }
                data_ = std::move(other.data_);
            }
            return *this;
        }

        result<void> start_execution() {
            std::lock_guard<std::mutex> lock(data_->data_mutex);
            if (data_->execution_state.load() != state_type::initialized) {
                return result<void>{detail::make_error_code(detail::context_error_code::invalid_state_transition)};
            }
            data_->execution_state.store(state_type::running);
            data_->state_cv.notify_all();
            return result<void>{};
        }

        result<void> set_result(const Output& result_value) {
            std::lock_guard<std::mutex> lock(data_->data_mutex);
            if (data_->execution_state.load() != state_type::running) {
                return result<void>{detail::make_error_code(detail::context_error_code::invalid_state_transition)};
            }
            data_->output = result_value;
            data_->execution_state.store(state_type::completed);
            data_->state_cv.notify_all();
            return result<void>{};
        }

        result<Output> get_result() const {
            std::unique_lock<std::mutex> lock(data_->data_mutex);
            data_->state_cv.wait(lock, [this]() {
                auto state = data_->execution_state.load();
                return state == state_type::completed;
            });
            if (data_->output.has_value()) {
                return result<Output>{data_->output.value()};
            }
            return result<Output>{detail::make_error_code(detail::context_error_code::result_not_available)};
        }

        void cancel() {
            std::lock_guard<std::mutex> lock(data_->data_mutex);
            data_->cancellation.cancel();
            data_->execution_state.store(state_type::cancelled);
            data_->state_cv.notify_all();
        }

        bool is_cancelled() const { return data_->cancellation.is_cancelled(); }
        state_type get_state() const { return data_->execution_state.load(); }
        bool is_running() const { return get_state() == state_type::running; }
        bool is_completed() const { return get_state() == state_type::completed; }
    };

    // Factory functions
    template<typename Input, typename Output>
    task_context<Input, Output> make_task_context() {
        return task_context<Input, Output>{};
    }

    template<typename Output>
    task_context<void, Output> make_void_input_context() {
        return task_context<void, Output>{};
    }
}

using namespace std::chrono_literals;

void test_basic_context_functionality() {
    std::cout << "\n=== Test 1: Basic Context Functionality ===" << std::endl;
    
    co_task::task_context<int, std::string> ctx;
    
    auto input_result = ctx.set_input(42);
    assert(input_result.has_value());
    std::cout << "✓ Input set successfully" << std::endl;
    
    auto get_input_result = ctx.get_input();
    assert(get_input_result.has_value());
    assert(get_input_result.value() == 42);
    std::cout << "✓ Input retrieved successfully: " << get_input_result.value() << std::endl;
    
    assert(ctx.get_state() == co_task::detail::task_execution_state::initialized);
    std::cout << "✓ Context initialized state correct" << std::endl;
    
    auto start_result = ctx.start_execution();
    assert(start_result.has_value());
    assert(ctx.get_state() == co_task::detail::task_execution_state::running);
    std::cout << "✓ Task execution started" << std::endl;
    
    auto result_set = ctx.set_result("Hello World");
    assert(result_set.has_value());
    assert(ctx.get_state() == co_task::detail::task_execution_state::completed);
    std::cout << "✓ Result set successfully" << std::endl;
    
    auto result = ctx.get_result();
    assert(result.has_value());
    assert(result.value() == "Hello World");
    std::cout << "✓ Result retrieved successfully: " << result.value() << std::endl;
    
    std::cout << "✓ Basic context functionality test passed" << std::endl;
}

void test_void_input_specialization() {
    std::cout << "\n=== Test 2: Void Input Specialization ===" << std::endl;
    
    co_task::task_context<void, int> ctx;
    
    assert(ctx.get_state() == co_task::detail::task_execution_state::initialized);
    std::cout << "✓ Void input context auto-initialized" << std::endl;
    
    auto start_result = ctx.start_execution();
    assert(start_result.has_value());
    assert(ctx.is_running());
    std::cout << "✓ Void input context started execution" << std::endl;
    
    auto result_set = ctx.set_result(123);
    assert(result_set.has_value());
    assert(ctx.is_completed());
    std::cout << "✓ Result set in void input context" << std::endl;
    
    auto result = ctx.get_result();
    assert(result.has_value());
    assert(result.value() == 123);
    std::cout << "✓ Void input specialization test passed: " << result.value() << std::endl;
}

void test_move_semantics() {
    std::cout << "\n=== Test 3: Move Semantics ===" << std::endl;
    
    co_task::task_context<std::string, int> ctx1;
    ctx1.set_input("movable input");
    ctx1.start_execution();
    ctx1.set_result(99);
    
    auto ctx2 = std::move(ctx1);
    assert(ctx2.is_completed());
    
    auto result = ctx2.get_result();
    assert(result.has_value());
    assert(result.value() == 99);
    std::cout << "✓ Move semantics test passed: " << result.value() << std::endl;
}

void test_async_operations() {
    std::cout << "\n=== Test 4: Async Operations ===" << std::endl;
    
    co_task::task_context<int, std::string> ctx;
    ctx.set_input(42);
    ctx.start_execution();
    
    std::thread worker([&ctx]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        ctx.set_result("async result");
    });
    
    auto result = ctx.get_result();
    assert(result.has_value());
    assert(result.value() == "async result");
    std::cout << "✓ Async operations test passed: " << result.value() << std::endl;
    
    worker.join();
}

void test_factory_functions() {
    std::cout << "\n=== Test 5: Factory Functions ===" << std::endl;
    
    auto ctx1 = co_task::make_task_context<int, std::string>();
    ctx1.set_input(123);
    assert(ctx1.get_input().value() == 123);
    std::cout << "✓ Basic factory function works" << std::endl;
    
    auto ctx2 = co_task::make_void_input_context<double>();
    assert(ctx2.get_state() == co_task::detail::task_execution_state::initialized);
    std::cout << "✓ Void input factory function works" << std::endl;
}

int main() {
    std::cout << "Testing co_task::task_context implementation..." << std::endl;
    
    try {
        test_basic_context_functionality();
        test_void_input_specialization();
        test_move_semantics();
        test_async_operations();
        test_factory_functions();
        
        std::cout << "\n=== All Standalone Context Tests Passed! ===" << std::endl;
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "Test failed with unknown exception" << std::endl;
        return 1;
    }
}