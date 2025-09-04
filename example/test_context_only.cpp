#include <iostream>
#include <string>
#include <cassert>

// Define basic task headers that context.hpp depends on
#include "../include/asio.hpp"

namespace task {
    namespace async_io = asio;
    using io_ctx_t = async_io::io_context;
    
    template <typename T>
    using awaitable_t = async_io::awaitable<T>;
}

#include "co_task/context.hpp"

void test_basic_compilation() {
    std::cout << "=== Basic Compilation Test ===" << std::endl;
    
    // Test basic template instantiation
    co_task::task_context<int, std::string> ctx1;
    co_task::task_context<void, int> ctx2;
    co_task::task_context<std::string, void> ctx3;
    co_task::task_context<void, void> ctx4;
    
    std::cout << "✓ All template specializations compile correctly" << std::endl;
    
    // Test basic operations
    auto result = ctx1.set_input(42);
    if (result.has_value()) {
        std::cout << "✓ Basic input setting works" << std::endl;
    }
    
    // Test factory functions
    auto factory_ctx = co_task::make_task_context<double, bool>();
    auto void_ctx = co_task::make_void_context();
    
    std::cout << "✓ Factory functions compile correctly" << std::endl;
    
    std::cout << "✓ All compilation tests passed!" << std::endl;
}

int main() {
    try {
        test_basic_compilation();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << std::endl;
        return 1;
    }
}