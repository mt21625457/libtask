#include <iostream>
#include <chrono>
#include <thread>
#include <atomic>

#include "co_task/scheduler.hpp"

int main() {
    std::cout << "Testing co_task scheduler implementation..." << std::endl;
    
    // Test 1: Basic scheduler creation
    {
        std::cout << "\n=== Test 1: Basic Scheduler Creation ===" << std::endl;
        auto scheduler = co_task::create_scheduler();
        std::cout << "✓ Scheduler created successfully" << std::endl;
        
        if (!scheduler->is_running()) {
            std::cout << "✓ Scheduler initially not running" << std::endl;
        }
    }
    
    // Test 2: Scheduler start/stop
    {
        std::cout << "\n=== Test 2: Scheduler Start/Stop ===" << std::endl;
        auto scheduler = co_task::create_scheduler(co_task::executor_type::cpu_bound, 2);
        
        if (scheduler->start()) {
            std::cout << "✓ Scheduler started successfully" << std::endl;
        } else {
            std::cout << "✗ Failed to start scheduler" << std::endl;
            return 1;
        }
        
        if (scheduler->is_running()) {
            std::cout << "✓ Scheduler is running" << std::endl;
        }
        
        // Give some time for threads to start
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        scheduler->stop();
        std::cout << "✓ Scheduler stopped" << std::endl;
        
        if (!scheduler->is_running()) {
            std::cout << "✓ Scheduler is not running after stop" << std::endl;
        }
    }
    
    // Test 3: Work posting and execution
    {
        std::cout << "\n=== Test 3: Work Posting and Execution ===" << std::endl;
        auto scheduler = co_task::create_scheduler(co_task::executor_type::mixed, 2);
        
        std::atomic<int> counter{0};
        std::atomic<int> high_priority_counter{0};
        
        if (!scheduler->start()) {
            std::cout << "✗ Failed to start scheduler" << std::endl;
            return 1;
        }
        
        // Post some normal priority work
        for (int i = 0; i < 5; ++i) {
            scheduler->post([&counter, i]() {
                counter++;
                std::cout << "  Normal work " << i << " executed, counter: " << counter.load() << std::endl;
            });
        }
        
        // Post some high priority work
        for (int i = 0; i < 3; ++i) {
            scheduler->post([&high_priority_counter, i]() {
                high_priority_counter++;
                std::cout << "  HIGH priority work " << i << " executed, counter: " << high_priority_counter.load() << std::endl;
            }, co_task::priority::high);
        }
        
        // Wait for work to complete
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        
        scheduler->stop();
        
        if (counter.load() == 5 && high_priority_counter.load() == 3) {
            std::cout << "✓ All work executed successfully" << std::endl;
        } else {
            std::cout << "✗ Work execution incomplete: normal=" << counter.load() 
                      << " high=" << high_priority_counter.load() << std::endl;
        }
    }
    
    // Test 4: ASIO integration
    {
        std::cout << "\n=== Test 4: ASIO Integration ===" << std::endl;
        auto scheduler = co_task::create_scheduler();
        
        if (!scheduler->start()) {
            std::cout << "✗ Failed to start scheduler" << std::endl;
            return 1;
        }
        
        // Test ASIO executor access
        auto executor = scheduler->get_executor();
        auto& io_context = scheduler->get_io_context();
        
        std::atomic<bool> asio_work_done{false};
        
        // Post work directly to ASIO
        task::async_io::post(executor, [&asio_work_done]() {
            asio_work_done = true;
            std::cout << "  ASIO work executed successfully" << std::endl;
        });
        
        // Wait for ASIO work to complete
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        
        scheduler->stop();
        
        if (asio_work_done.load()) {
            std::cout << "✓ ASIO integration working" << std::endl;
        } else {
            std::cout << "✗ ASIO work not executed" << std::endl;
        }
    }
    
    // Test 5: Configuration test
    {
        std::cout << "\n=== Test 5: Configuration ===" << std::endl;
        co_task::executor_config config{
            co_task::executor_type::io_bound, 
            co_task::priority::high, 
            4, 
            "test_scheduler"
        };
        
        auto scheduler = co_task::create_scheduler(config);
        const auto& retrieved_config = scheduler->get_config();
        
        if (retrieved_config.type == co_task::executor_type::io_bound &&
            retrieved_config.prio == co_task::priority::high &&
            retrieved_config.thread_count == 4 &&
            retrieved_config.name == "test_scheduler") {
            std::cout << "✓ Configuration stored and retrieved correctly" << std::endl;
        } else {
            std::cout << "✗ Configuration mismatch" << std::endl;
        }
    }
    
    std::cout << "\n=== All Tests Completed ===" << std::endl;
    return 0;
}