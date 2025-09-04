#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <vector>
#include <atomic>
#include <cassert>

#include "co_task/context.hpp"

using namespace std::chrono_literals;

void test_basic_context_functionality() {
    std::cout << "\n=== Test 1: Basic Context Functionality ===" << std::endl;
    
    // Test basic Input/Output context
    co_task::task_context<int, std::string> ctx;
    
    // Test input setting and getting
    auto input_result = ctx.set_input(42);
    assert(input_result.has_value());
    std::cout << "✓ Input set successfully" << std::endl;
    
    auto get_input_result = ctx.get_input();
    assert(get_input_result.has_value());
    assert(get_input_result.value() == 42);
    std::cout << "✓ Input retrieved successfully: " << get_input_result.value() << std::endl;
    
    // Test state transitions
    assert(ctx.get_state() == co_task::detail::task_execution_state::initialized);
    std::cout << "✓ Context initialized state correct" << std::endl;
    
    auto start_result = ctx.start_execution();
    assert(start_result.has_value());
    assert(ctx.get_state() == co_task::detail::task_execution_state::running);
    std::cout << "✓ Task execution started" << std::endl;
    
    // Set result
    auto result_set = ctx.set_result("Hello World");
    assert(result_set.has_value());
    assert(ctx.get_state() == co_task::detail::task_execution_state::completed);
    std::cout << "✓ Result set successfully" << std::endl;
    
    // Get result
    auto result = ctx.get_result();
    assert(result.has_value());
    assert(result.value() == "Hello World");
    std::cout << "✓ Result retrieved successfully: " << result.value() << std::endl;
    
    std::cout << "✓ Basic context functionality test passed" << std::endl;
}

void test_void_input_specialization() {
    std::cout << "\n=== Test 2: Void Input Specialization ===" << std::endl;
    
    co_task::task_context<void, int> ctx;
    
    // Void input context should be auto-initialized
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

void test_void_output_specialization() {
    std::cout << "\n=== Test 3: Void Output Specialization ===" << std::endl;
    
    co_task::task_context<std::string, void> ctx;
    
    // Set input
    auto input_result = ctx.set_input("test input");
    assert(input_result.has_value());
    std::cout << "✓ Input set in void output context" << std::endl;
    
    auto start_result = ctx.start_execution();
    assert(start_result.has_value());
    assert(ctx.is_running());
    std::cout << "✓ Void output context started execution" << std::endl;
    
    // Set completion (no actual result value needed)
    auto completed_result = ctx.set_completed();
    assert(completed_result.has_value());
    assert(ctx.is_completed());
    std::cout << "✓ Task marked as completed" << std::endl;
    
    // Get void result
    auto result = ctx.get_result();
    assert(result.has_value());
    std::cout << "✓ Void output specialization test passed" << std::endl;
}

void test_void_both_specialization() {
    std::cout << "\n=== Test 4: Void Input/Output Specialization ===" << std::endl;
    
    co_task::task_context<void, void> ctx;
    
    // Should be auto-initialized
    assert(ctx.get_state() == co_task::detail::task_execution_state::initialized);
    std::cout << "✓ Void both context auto-initialized" << std::endl;
    
    auto start_result = ctx.start_execution();
    assert(start_result.has_value());
    assert(ctx.is_running());
    std::cout << "✓ Void both context started execution" << std::endl;
    
    auto completed_result = ctx.set_completed();
    assert(completed_result.has_value());
    assert(ctx.is_completed());
    std::cout << "✓ Void both context completed" << std::endl;
    
    auto result = ctx.get_result();
    assert(result.has_value());
    std::cout << "✓ Void both specialization test passed" << std::endl;
}

void test_error_handling() {
    std::cout << "\n=== Test 5: Error Handling ===" << std::endl;
    
    co_task::task_context<int, std::string> ctx;
    
    // Test setting input twice (should fail)
    ctx.set_input(42);
    auto duplicate_input = ctx.set_input(43);
    assert(!duplicate_input.has_value());
    assert(co_task::detail::context_error_code::context_already_initialized == 
           static_cast<co_task::detail::context_error_code>(duplicate_input.error().value()));
    std::cout << "✓ Duplicate input setting properly rejected" << std::endl;
    
    // Test starting without initialization (create new context)
    co_task::task_context<int, std::string> ctx2;
    auto premature_start = ctx2.start_execution();
    assert(!premature_start.has_value());
    std::cout << "✓ Premature execution start properly rejected" << std::endl;
    
    // Test setting result before running
    ctx.start_execution();
    ctx.set_error(co_task::make_error_code(co_task::task_error_code::execution_failed));
    assert(ctx.get_state() == co_task::detail::task_execution_state::failed);
    std::cout << "✓ Error state setting works correctly" << std::endl;
    
    auto error_result = ctx.get_result();
    assert(!error_result.has_value());
    assert(error_result.error() == co_task::make_error_code(co_task::task_error_code::execution_failed));
    std::cout << "✓ Error propagation test passed" << std::endl;
}

void test_cancellation() {
    std::cout << "\n=== Test 6: Cancellation Support ===" << std::endl;
    
    co_task::task_context<int, std::string> ctx;
    ctx.set_input(42);
    ctx.start_execution();
    
    assert(!ctx.is_cancelled());
    std::cout << "✓ Initial cancellation state correct" << std::endl;
    
    ctx.cancel();
    assert(ctx.is_cancelled());
    assert(ctx.get_state() == co_task::detail::task_execution_state::cancelled);
    std::cout << "✓ Cancellation works correctly" << std::endl;
    
    auto cancelled_result = ctx.get_result();
    assert(!cancelled_result.has_value());
    assert(static_cast<co_task::detail::context_error_code>(cancelled_result.error().value()) == 
           co_task::detail::context_error_code::operation_cancelled);
    std::cout << "✓ Cancelled result handling test passed" << std::endl;
}

void test_timeout_functionality() {
    std::cout << "\n=== Test 7: Timeout Functionality ===" << std::endl;
    
    co_task::task_context<int, std::string> ctx;
    ctx.set_input(42);
    ctx.start_execution();
    
    // Try to get result with very short timeout (should timeout)
    auto timeout_result = ctx.get_result_for(std::chrono::milliseconds(10));
    assert(!timeout_result.has_value());
    assert(static_cast<co_task::detail::context_error_code>(timeout_result.error().value()) == 
           co_task::detail::context_error_code::timeout_expired);
    std::cout << "✓ Timeout functionality works correctly" << std::endl;
    
    // Now set the result and try again
    ctx.set_result("completed");
    auto success_result = ctx.get_result_for(std::chrono::milliseconds(100));
    assert(success_result.has_value());
    assert(success_result.value() == "completed");
    std::cout << "✓ Timeout with completion test passed" << std::endl;
}

void test_async_operations() {
    std::cout << "\n=== Test 8: Async Operations ===" << std::endl;
    
    co_task::task_context<int, std::string> ctx;
    ctx.set_input(42);
    ctx.start_execution();
    
    // Get result asynchronously
    auto future_result = ctx.get_result_async();
    
    // Simulate some work, then set result
    std::thread worker([&ctx]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        ctx.set_result("async result");
    });
    
    // Wait for async result
    auto async_result = future_result.get();
    assert(async_result.has_value());
    assert(async_result.value() == "async result");
    std::cout << "✓ Async result retrieval test passed: " << async_result.value() << std::endl;
    
    worker.join();
}

void test_move_semantics() {
    std::cout << "\n=== Test 9: Move Semantics ===" << std::endl;
    
    co_task::task_context<std::string, int> ctx1;
    ctx1.set_input("movable input");
    ctx1.start_execution();
    ctx1.set_result(99);
    
    // Test move constructor
    auto ctx2 = std::move(ctx1);
    assert(ctx2.is_completed());
    
    auto result = ctx2.get_result();
    assert(result.has_value());
    assert(result.value() == 99);
    std::cout << "✓ Move constructor test passed" << std::endl;
    
    // Test move assignment
    co_task::task_context<std::string, int> ctx3;
    ctx3 = std::move(ctx2);
    assert(ctx3.is_completed());
    
    auto result2 = ctx3.get_result();
    assert(result2.has_value());
    assert(result2.value() == 99);
    std::cout << "✓ Move assignment test passed" << std::endl;
}

void test_execution_duration() {
    std::cout << "\n=== Test 10: Execution Duration Tracking ===" << std::endl;
    
    co_task::task_context<int, std::string> ctx;
    ctx.set_input(42);
    
    // Initially no duration
    auto initial_duration = ctx.get_execution_duration();
    assert(initial_duration == std::chrono::duration<double>::zero());
    std::cout << "✓ Initial duration is zero" << std::endl;
    
    ctx.start_execution();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    ctx.set_result("timing test");
    
    auto final_duration = ctx.get_execution_duration();
    assert(final_duration > std::chrono::duration<double>::zero());
    assert(final_duration >= std::chrono::milliseconds(90)); // Allow for timing variance
    std::cout << "✓ Execution duration tracking works: " 
              << final_duration.count() << " seconds" << std::endl;
}

void test_factory_functions() {
    std::cout << "\n=== Test 11: Factory Functions ===" << std::endl;
    
    // Test basic factory
    auto ctx1 = co_task::make_task_context<int, std::string>();
    ctx1.set_input(123);
    assert(ctx1.get_input().value() == 123);
    std::cout << "✓ Basic factory function works" << std::endl;
    
    // Test void input factory
    auto ctx2 = co_task::make_void_input_context<double>();
    assert(ctx2.get_state() == co_task::detail::task_execution_state::initialized);
    std::cout << "✓ Void input factory function works" << std::endl;
    
    // Test void output factory
    auto ctx3 = co_task::make_void_output_context<float>();
    ctx3.set_input(3.14f);
    assert(ctx3.get_input().value() == 3.14f);
    std::cout << "✓ Void output factory function works" << std::endl;
    
    // Test void both factory
    auto ctx4 = co_task::make_void_context();
    assert(ctx4.get_state() == co_task::detail::task_execution_state::initialized);
    std::cout << "✓ Void both factory function works" << std::endl;
}

void test_thread_safety() {
    std::cout << "\n=== Test 12: Thread Safety ===" << std::endl;
    
    co_task::task_context<int, std::vector<int>> ctx;
    ctx.set_input(100);
    ctx.start_execution();
    
    std::atomic<int> completed_threads{0};
    std::vector<std::thread> threads;
    
    // Start multiple threads trying to access the context
    for (int i = 0; i < 5; ++i) {
        threads.emplace_back([&ctx, i, &completed_threads]() {
            // Simulate some work
            std::this_thread::sleep_for(std::chrono::milliseconds(10 + i * 5));
            
            // Check state (should be thread-safe)
            auto state = ctx.get_state();
            (void)state; // Suppress unused variable warning
            
            completed_threads++;
        });
    }
    
    // One thread sets the result
    std::thread result_setter([&ctx]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        std::vector<int> result = {1, 2, 3, 4, 5};
        ctx.set_result(std::move(result));
    });
    
    // Wait for all threads
    for (auto& t : threads) {
        t.join();
    }
    result_setter.join();
    
    assert(completed_threads == 5);
    assert(ctx.is_completed());
    
    auto final_result = ctx.get_result();
    assert(final_result.has_value());
    assert(final_result.value().size() == 5);
    std::cout << "✓ Thread safety test passed with " << completed_threads << " threads" << std::endl;
}

int main() {
    std::cout << "Testing co_task::task_context implementation..." << std::endl;
    
    try {
        test_basic_context_functionality();
        test_void_input_specialization();
        test_void_output_specialization();
        test_void_both_specialization();
        test_error_handling();
        test_cancellation();
        test_timeout_functionality();
        test_async_operations();
        test_move_semantics();
        test_execution_duration();
        test_factory_functions();
        test_thread_safety();
        
        std::cout << "\n=== All Context Tests Passed! ===" << std::endl;
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "Test failed with unknown exception" << std::endl;
        return 1;
    }
}