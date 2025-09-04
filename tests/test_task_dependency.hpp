#pragma once

#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <atomic>
#include <vector>
#include <chrono>
#include <thread>
#include <future>
#include <co_task/task.hpp>

namespace co_task {
namespace test {

/**
 * @brief 任务依赖管理系统单元测试
 * 测试范围：
 * 1. 基础依赖关系建立和执行顺序验证
 * 2. 复杂依赖图的正确性验证（菱形依赖、链式依赖）
 * 3. 依赖关系动态修改功能
 * 4. 循环依赖检测和异常处理
 * 5. 并发任务依赖的线程安全性
 * 6. 批量任务依赖管理
 */
class TaskDependencyTest : public ::testing::Test {
protected:
    void SetUp() override {
        scheduler = co_task::create_scheduler();
        execution_order.clear();
        execution_counter = 0;
    }

    void TearDown() override {
        scheduler.clear();
    }

    // 测试辅助工具
    co_task::scheduler scheduler;
    std::atomic<int> execution_counter{0};
    std::vector<std::string> execution_order;
    std::mutex order_mutex;

    void record_execution(const std::string& task_name) {
        std::lock_guard<std::mutex> lock(order_mutex);
        execution_order.push_back(task_name);
        execution_counter++;
    }

    template<typename Duration>
    void wait_for_tasks(int expected_count, Duration timeout) {
        auto start = std::chrono::steady_clock::now();
        while (execution_counter.load() < expected_count) {
            if (std::chrono::steady_clock::now() - start > timeout) {
                FAIL() << "Timeout waiting for tasks to complete. Expected: " 
                       << expected_count << ", Got: " << execution_counter.load();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
};

// 测试1: 基础前置后继依赖关系
TEST_F(TaskDependencyTest, BasicPrecedeSucceedDependency) {
    auto task_a = scheduler.defer([this]() { 
        record_execution("A");
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    });
    
    auto task_b = scheduler.defer([this]() { 
        record_execution("B");
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    });
    
    auto task_c = scheduler.defer([this]() { 
        record_execution("C");
    });

    // 建立依赖关系: A -> B -> C
    task_a.precede(task_b);
    task_b.precede(task_c);
    
    // 验证依赖关系查询
    EXPECT_EQ(task_a.num_successors(), 1);
    EXPECT_EQ(task_b.num_predecessors(), 1);
    EXPECT_EQ(task_b.num_successors(), 1);
    EXPECT_EQ(task_c.num_predecessors(), 1);

    scheduler.run(std::move(task_a), std::move(task_b), std::move(task_c));
    wait_for_tasks(3, std::chrono::seconds(5));

    // 验证执行顺序
    ASSERT_EQ(execution_order.size(), 3);
    EXPECT_EQ(execution_order[0], "A");
    EXPECT_EQ(execution_order[1], "B");
    EXPECT_EQ(execution_order[2], "C");
}

// 测试2: 使用succeed()方法建立依赖
TEST_F(TaskDependencyTest, SucceedMethodDependency) {
    auto task_a = scheduler.defer([this]() { record_execution("A"); });
    auto task_b = scheduler.defer([this]() { record_execution("B"); });
    auto task_c = scheduler.defer([this]() { record_execution("C"); });

    // 使用succeed方法: C依赖于A和B
    task_c.succeed(task_a, task_b);
    
    EXPECT_EQ(task_c.num_predecessors(), 2);
    EXPECT_EQ(task_a.num_successors(), 1);
    EXPECT_EQ(task_b.num_successors(), 1);

    scheduler.run(std::move(task_a), std::move(task_b), std::move(task_c));
    wait_for_tasks(3, std::chrono::seconds(5));

    // 验证A和B都在C之前执行
    ASSERT_EQ(execution_order.size(), 3);
    EXPECT_EQ(execution_order[2], "C"); // C最后执行
    
    // A和B可以并行执行，顺序不固定
    std::set<std::string> first_two(execution_order.begin(), execution_order.begin() + 2);
    EXPECT_EQ(first_two, std::set<std::string>({"A", "B"}));
}

// 测试3: 复杂菱形依赖图
TEST_F(TaskDependencyTest, DiamondDependencyGraph) {
    auto load_data = scheduler.defer([this]() { 
        record_execution("load_data");
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    });
    
    auto process_1 = scheduler.defer([this]() { 
        record_execution("process_1");
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    });
    
    auto process_2 = scheduler.defer([this]() { 
        record_execution("process_2");
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    });
    
    auto merge_results = scheduler.defer([this]() { 
        record_execution("merge_results");
    });

    // 建立菱形依赖: load_data -> {process_1, process_2} -> merge_results
    load_data.precede(process_1, process_2);
    merge_results.succeed(process_1, process_2);

    scheduler.run(std::move(load_data), std::move(process_1), 
                  std::move(process_2), std::move(merge_results));
    wait_for_tasks(4, std::chrono::seconds(10));

    // 验证执行顺序
    ASSERT_EQ(execution_order.size(), 4);
    EXPECT_EQ(execution_order[0], "load_data");
    EXPECT_EQ(execution_order[3], "merge_results");
    
    // process_1和process_2可以并行执行
    std::set<std::string> middle_two(execution_order.begin() + 1, execution_order.begin() + 3);
    EXPECT_EQ(middle_two, std::set<std::string>({"process_1", "process_2"}));
}

// 测试4: 全局依赖管理函数
TEST_F(TaskDependencyTest, GlobalDependencyFunctions) {
    auto task_a = scheduler.defer([this]() { record_execution("A"); });
    auto task_b = scheduler.defer([this]() { record_execution("B"); });
    auto task_c = scheduler.defer([this]() { record_execution("C"); });

    // 使用全局函数建立依赖
    co_task::set_task_order(task_a, task_b);
    co_task::set_task_order(task_b, {std::ref(task_c)});

    scheduler.run(std::move(task_a), std::move(task_b), std::move(task_c));
    wait_for_tasks(3, std::chrono::seconds(5));

    ASSERT_EQ(execution_order.size(), 3);
    EXPECT_EQ(execution_order[0], "A");
    EXPECT_EQ(execution_order[1], "B");
    EXPECT_EQ(execution_order[2], "C");
}

// 测试5: 依赖关系动态修改
TEST_F(TaskDependencyTest, DynamicDependencyModification) {
    auto task_a = scheduler.defer([this]() { record_execution("A"); });
    auto task_b = scheduler.defer([this]() { record_execution("B"); });
    auto task_c = scheduler.defer([this]() { record_execution("C"); });

    // 初始依赖: A -> B -> C
    task_a.precede(task_b);
    task_b.precede(task_c);
    
    EXPECT_EQ(task_b.num_predecessors(), 1);
    EXPECT_EQ(task_b.num_successors(), 1);

    // 移除B->C的依赖关系
    task_b.remove_successors(task_c);
    
    EXPECT_EQ(task_b.num_successors(), 0);
    EXPECT_EQ(task_c.num_predecessors(), 0);

    // 添加A->C的直接依赖
    task_a.precede(task_c);
    
    EXPECT_EQ(task_a.num_successors(), 2);
    EXPECT_EQ(task_c.num_predecessors(), 1);

    scheduler.run(std::move(task_a), std::move(task_b), std::move(task_c));
    wait_for_tasks(3, std::chrono::seconds(5));

    // A必须最先执行，B和C可以并行
    ASSERT_EQ(execution_order.size(), 3);
    EXPECT_EQ(execution_order[0], "A");
}

// 测试6: 循环依赖检测
TEST_F(TaskDependencyTest, CircularDependencyDetection) {
    auto task_a = scheduler.defer([this]() { record_execution("A"); });
    auto task_b = scheduler.defer([this]() { record_execution("B"); });
    auto task_c = scheduler.defer([this]() { record_execution("C"); });

    // 建立正常依赖 A -> B -> C
    task_a.precede(task_b);
    task_b.precede(task_c);

    // 尝试创建循环依赖 C -> A (应该被检测并抛出异常)
    EXPECT_THROW(task_c.precede(task_a), co_task::circular_dependency_error);
    
    // 验证原有依赖关系未被破坏
    EXPECT_EQ(task_a.num_successors(), 1);
    EXPECT_EQ(task_b.num_predecessors(), 1);
    EXPECT_EQ(task_b.num_successors(), 1);
    EXPECT_EQ(task_c.num_predecessors(), 1);
}

// 测试7: 并发依赖管理线程安全性
TEST_F(TaskDependencyTest, ConcurrentDependencyManagement) {
    const int num_tasks = 100;
    std::vector<co_task::task_handle> tasks;
    
    // 创建大量任务
    for (int i = 0; i < num_tasks; ++i) {
        tasks.push_back(scheduler.defer([this, i]() {
            record_execution("task_" + std::to_string(i));
        }));
    }

    // 多线程并发建立依赖关系
    std::vector<std::thread> dependency_threads;
    std::atomic<int> error_count{0};

    for (int t = 0; t < 4; ++t) {
        dependency_threads.emplace_back([&, t]() {
            try {
                for (int i = t; i < num_tasks - 1; i += 4) {
                    tasks[i].precede(tasks[i + 1]);
                    std::this_thread::sleep_for(std::chrono::microseconds(1));
                }
            } catch (const std::exception& e) {
                error_count++;
            }
        });
    }

    for (auto& t : dependency_threads) {
        t.join();
    }

    // 验证没有发生数据竞争或异常
    EXPECT_EQ(error_count.load(), 0);
    
    // 运行所有任务
    for (auto& task : tasks) {
        scheduler.run(std::move(task));
    }
    
    wait_for_tasks(num_tasks, std::chrono::seconds(30));
    EXPECT_EQ(execution_counter.load(), num_tasks);
}

// 测试8: 空任务句柄处理
TEST_F(TaskDependencyTest, EmptyTaskHandleHandling) {
    co_task::task_handle empty_task;
    
    EXPECT_TRUE(empty_task.empty());
    EXPECT_FALSE(static_cast<bool>(empty_task));
    
    auto valid_task = scheduler.defer([this]() { record_execution("valid"); });
    EXPECT_FALSE(valid_task.empty());
    EXPECT_TRUE(static_cast<bool>(valid_task));
    
    // 空任务句柄的依赖操作应该是安全的（无操作）
    EXPECT_NO_THROW(empty_task.precede(valid_task));
    EXPECT_NO_THROW(valid_task.precede(empty_task));
    
    EXPECT_EQ(valid_task.num_predecessors(), 0);
    EXPECT_EQ(valid_task.num_successors(), 0);
}

// 测试9: 任务句柄移动语义
TEST_F(TaskDependencyTest, TaskHandleMoveSemantics) {
    auto task_a = scheduler.defer([this]() { record_execution("A"); });
    auto task_b = scheduler.defer([this]() { record_execution("B"); });
    
    // 测试移动构造
    auto moved_task_a = std::move(task_a);
    EXPECT_TRUE(task_a.empty());        // 原任务句柄应该为空
    EXPECT_FALSE(moved_task_a.empty()); // 新任务句柄应该有效
    
    // 建立依赖关系
    moved_task_a.precede(task_b);
    
    // 测试移动赋值
    task_a = std::move(moved_task_a);
    EXPECT_TRUE(moved_task_a.empty());
    EXPECT_FALSE(task_a.empty());
    
    scheduler.run(std::move(task_a), std::move(task_b));
    wait_for_tasks(2, std::chrono::seconds(5));
    
    ASSERT_EQ(execution_order.size(), 2);
    EXPECT_EQ(execution_order[0], "A");
    EXPECT_EQ(execution_order[1], "B");
}

// 测试10: 大规模依赖图性能测试
TEST_F(TaskDependencyTest, LargeScaleDependencyGraph) {
    const int chain_length = 1000;
    std::vector<co_task::task_handle> chain;
    
    auto start_time = std::chrono::high_resolution_clock::now();
    
    // 创建长链式依赖
    for (int i = 0; i < chain_length; ++i) {
        chain.push_back(scheduler.defer([this, i]() {
            record_execution("task_" + std::to_string(i));
        }));
        
        if (i > 0) {
            chain[i - 1].precede(chain[i]);
        }
    }
    
    auto setup_time = std::chrono::high_resolution_clock::now();
    auto setup_duration = std::chrono::duration_cast<std::chrono::milliseconds>(
        setup_time - start_time).count();
    
    // 依赖关系建立应该很快（< 100ms for 1000 tasks）
    EXPECT_LT(setup_duration, 100);
    
    // 运行任务链
    for (auto& task : chain) {
        scheduler.run(std::move(task));
    }
    
    wait_for_tasks(chain_length, std::chrono::seconds(60));
    
    // 验证所有任务都按顺序执行
    ASSERT_EQ(execution_order.size(), chain_length);
    for (int i = 0; i < chain_length; ++i) {
        EXPECT_EQ(execution_order[i], "task_" + std::to_string(i));
    }
}

} // namespace test
} // namespace co_task