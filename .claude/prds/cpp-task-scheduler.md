---
name: co-task
description: Modern ASIO-based C++ coroutine task scheduling framework for application developers
status: backlog
created: 2025-09-04T02:48:35Z
---

# PRD: co_task

## Executive Summary

**co_task** 是一个现代化、基于 ASIO 的 C++ 协程任务调度框架，专为应用程序开发者设计。通过借鉴 Taskflow、oneTBB 和 Folly 等优秀框架的设计理念，提供极简的 API 接口和强大的任务上下文系统，让开发者能够以最少的代码实现高效的协程任务调度功能。

## Problem Statement

### 当前 libtask 框架问题分析
1. **过度复杂的架构层次**:
   ```cpp
   // 当前需要多步初始化
   task_scheduler scheduler;              // 管理多个 task_group
   std::shared_ptr<task_group> tg;
   scheduler.create_tg("group", tg);      // 步骤1: 创建任务组 (不必要)
   
   std::shared_ptr<async_executor> ex;
   tg->create_ex("executor", ex);         // 步骤2: 创建执行器
   ex->start("thread_name");              // 步骤3: 启动线程
   ```

2. **缺乏调度器发现机制**: 调用者无法快速找到应该使用的调度器
3. **协作开发管理困难**: 多人开发时，缺乏统一的调度器管理框架
4. **不必要的 task_group 抽象**: 用户实际只需要一个调度器
5. **资源管理复杂**: 需要手动管理 shared_ptr、线程生命周期等
6. **API 不直观**: 用户期望直接使用调度器，而不是通过中间层

### 为什么现在解决这个问题很重要
- C++ 生态中缺少真正简洁易用的任务调度框架
- 现有解决方案要么过于复杂（如直接使用 std::thread），要么学习成本高
- 应用开发者需要专注业务逻辑而不是调度细节

## User Stories

### 主要用户画像
- **应用程序开发者**: 需要并行处理但不想深入调度细节
- **系统架构师**: 需要可靠高效的任务调度解决方案
- **性能优化工程师**: 需要细粒度的控制和观测能力

### 详细用户旅程

**作为应用开发者，我希望能够:**
```cpp
// 基于 ASIO 的极简调度设计
auto scheduler = co_co_task::create_scheduler();
scheduler.post([]() { 
    std::cout << "Hello World\n"; 
});
// 异步执行，无需手动确认
```

**作为协程开发者，我希望能够:**
```cpp
// 直接使用 ASIO 的 co_spawn，获取调度器的 executor
auto scheduler = co_co_task::create_scheduler();
asio::co_spawn(scheduler.get_executor(), []() -> asio::awaitable<void> {
    co_await async_operation();
    std::cout << "Coroutine completed\n";
    co_return;
}, asio::detached);
```

**作为协作开发的团队成员，我希望能够:**
```cpp
// 安全的调度器注册，避免名称冲突
void init_my_module() {
    std::error_code ec;
    auto scheduler = co_co_task::create_scheduler();
    
    bool success = co_co_task::register_scheduler(ec, "my_module", scheduler);
    if (!success) {
        if (ec == co_co_task::error_code::scheduler_name_exists) {
            std::cerr << "模块调度器名称冲突！" << std::endl;
            // 处理冲突，比如使用带版本号的名称
            success = co_co_task::register_scheduler(ec, "my_module_v2", scheduler);
        }
    }
}

// 快速发现和使用调度器
void my_module_function() {
    auto scheduler = co_co_task::get_scheduler("my_module");
    scheduler.post(my_work);  // 使用 ASIO post 接口
}

// 使用原生 ASIO 接口
auto scheduler = co_co_task::get_scheduler("my_module");
asio::post(scheduler.get_executor(), work_function);
asio::co_spawn(scheduler.get_executor(), coroutine_function, asio::detached);
```

### 痛点解决
- **基于 ASIO 标准**: 使用成熟的 `asio::post` 和 `asio::co_spawn` 接口
- **统一管理框架**: 提供全局注册表，协作开发时统一管理调度器
- **名称唯一性保证**: 注册时强制名称唯一，避免调度器冲突
- **完善错误处理**: 使用 `std::error_code` 提供详细的失败原因
- **快速发现机制**: `co_co_task::get_scheduler(name)` 让调用者快速找到调度器
- **原生 ASIO 兼容**: `get_executor()` 返回标准 ASIO executor，无缝集成
- **零学习成本**: 熟悉 ASIO 的开发者直接上手

## Requirements

### Functional Requirements

#### 核心调度功能
1. **基于 ASIO 的调度器创建与执行器类型系统 (🚀 新增特性)**
   ```cpp
   namespace co_task {
       // 执行器类型枚举 (借鉴 Folly 设计)
       enum class executor_type {
           cpu_bound,      // CPU密集型任务 - 适合计算密集型操作
           io_bound,       // I/O密集型任务 - 适合网络/文件操作
           mixed,          // 混合型任务 - 默认类型，平衡CPU和I/O
           realtime        // 实时任务 - 高优先级，低延迟保证
       };
       
       // 执行器优先级
       enum class executor_priority {
           lowest = 0,
           low = 1, 
           normal = 2,     // 默认优先级
           high = 3,
           highest = 4
       };
       
       // 调度器配置结构
       struct scheduler_config {
           executor_type type = executor_type::mixed;
           executor_priority priority = executor_priority::normal;
           std::size_t thread_pool_size = 0;  // 0 = 自动检测 CPU 核心数
           std::chrono::milliseconds keepalive_timeout = std::chrono::milliseconds{60000};
           bool enable_work_stealing = true;
           std::string name;  // 调度器名称，用于调试和监控
       };
   }
   
   // 基础调度器创建
   auto scheduler = co_task::create_scheduler();  // 创建默认调度器(mixed类型)
   
   // 指定类型创建调度器
   auto cpu_scheduler = co_task::create_scheduler(co_task::executor_type::cpu_bound);
   auto io_scheduler = co_task::create_scheduler(co_task::executor_type::io_bound);
   auto realtime_scheduler = co_task::create_scheduler(co_task::executor_type::realtime);
   
   // 高级配置创建调度器  
   co_task::scheduler_config config;
   config.type = co_task::executor_type::cpu_bound;
   config.priority = co_task::executor_priority::high;
   config.thread_pool_size = 8;
   config.name = "math_compute_pool";
   auto configured_scheduler = co_task::create_scheduler(config);
   
   // 全局预定义执行器访问 (类似 Folly 设计)
   auto& cpu_exec = co_task::get_cpu_executor();        // 全局CPU执行器
   auto& io_exec = co_task::get_io_executor();          // 全局I/O执行器  
   auto& realtime_exec = co_task::get_realtime_executor(); // 全局实时执行器
   auto& default_exec = co_task::get_global_executor();    // 全局默认执行器
   
   // 执行器间任务迁移 (借鉴 Folly 的 via 模式)
   class scheduler {
   public:
       // 将任务提交到指定类型的执行器
       template<typename F>
       auto via(executor_type type, F&& func) -> task_handle;
       
       // 将任务提交到指定优先级执行器
       template<typename F>  
       auto via(executor_priority priority, F&& func) -> task_handle;
       
       // 组合类型和优先级
       template<typename F>
       auto via(executor_type type, executor_priority priority, F&& func) -> task_handle;
   };
   ```

2. **调度器注册和发现（带错误处理）**
   ```cpp
   // 注册调度器 - 必须名称唯一，使用 string_view 高效传参
   std::error_code ec;
   bool success = co_co_task::register_scheduler(ec, "my_module", scheduler);
   if (!success) {
       if (ec == co_co_task::error_code::scheduler_name_exists) {
           std::cout << "调度器名称已存在" << std::endl;
       }
       // 处理注册失败
   }
   
   // 快速发现和获取
   auto found_scheduler = co_co_task::get_scheduler("my_module");
   
   // 检查是否存在
   if (co_co_task::has_scheduler("my_module")) {
       // 使用已存在的调度器
   }
   ```

3. **ASIO post 接口任务调度**
   ```cpp
   scheduler.post(lambda_function);            // 使用 ASIO post 异步执行
   
   // 或者直接使用原生 ASIO 接口
   asio::post(scheduler.get_executor(), lambda_function);
   ```

4. **任务句柄与依赖管理系统 (🚀 新增特性)**
   ```cpp
   namespace co_task {
       // 任务句柄类 - 借鉴 TBB 和 Taskflow 设计
       class task_handle {
       public:
           // 移动构造和赋值 (不可复制，保证唯一性)
           task_handle() = default;
           task_handle(const task_handle&) = delete;
           task_handle(task_handle&& other) noexcept;
           task_handle& operator=(const task_handle&) = delete;  
           task_handle& operator=(task_handle&& other) noexcept;
           
           // 状态查询
           bool empty() const noexcept;
           bool is_ready() const noexcept;
           explicit operator bool() const noexcept;
           
           // 依赖管理 API (借鉴 Taskflow)
           template<typename... Tasks>
           task_handle& precede(Tasks&&... successors);    // A.precede(B, C) => A -> B, A -> C
           
           template<typename... Tasks>  
           task_handle& succeed(Tasks&&... predecessors);  // C.succeed(A, B) => A -> C, B -> C
           
           // 移除依赖关系
           template<typename... Tasks>
           void remove_predecessors(Tasks&&... predecessors);
           
           template<typename... Tasks>
           void remove_successors(Tasks&&... successors);
           
           // 查询依赖信息
           std::size_t num_predecessors() const noexcept;
           std::size_t num_successors() const noexcept;
       };
       
       // 调度器增强 API
       class scheduler {
       public:
           // 延迟任务创建 (返回句柄，但不立即执行)
           template<typename F>
           task_handle defer(F&& callable);
           
           // 运行指定任务句柄
           void run(task_handle&& handle);
           
           // 批量运行多个任务
           template<typename... Handles>
           void run(Handles&&... handles);
           
           // 等待所有任务完成
           void wait_all();
           
           // 现有的 post 接口保持不变...
           template<typename F>
           void post(F&& callable);
       };
       
       // 全局依赖管理函数 (借鉴 TBB 设计)
       void set_task_order(task_handle& predecessor, task_handle& successor);
       void set_task_order(task_handle& predecessor, std::initializer_list<std::reference_wrapper<task_handle>> successors);
   }
   
   // 使用示例 1: 基础依赖管理
   auto scheduler = co_task::create_scheduler();
   
   auto task_a = scheduler.defer([]{ std::cout << "Task A\n"; });
   auto task_b = scheduler.defer([]{ std::cout << "Task B\n"; });  
   auto task_c = scheduler.defer([]{ std::cout << "Task C\n"; });
   
   // 建立依赖关系：A -> B -> C
   task_a.precede(task_b);
   task_b.precede(task_c);
   
   // 或者使用全局函数
   co_task::set_task_order(task_a, task_b);
   co_task::set_task_order(task_b, task_c);
   
   // 启动执行
   scheduler.run(std::move(task_a), std::move(task_b), std::move(task_c));
   scheduler.wait_all();
   
   // 使用示例 2: 复杂依赖图
   auto load_data = scheduler.defer([]{ return load_database(); });
   auto process_1 = scheduler.defer([](){ return process_part_1(); });
   auto process_2 = scheduler.defer([](){ return process_part_2(); });
   auto merge_results = scheduler.defer([](){ return merge_data(); });
   
   // 建立菱形依赖: load_data -> {process_1, process_2} -> merge_results
   load_data.precede(process_1, process_2);
   merge_results.succeed(process_1, process_2);
   
   scheduler.run(std::move(load_data), std::move(process_1), 
                std::move(process_2), std::move(merge_results));
   scheduler.wait_all();
   ```

5. **任务上下文（task_context）设计**
   ```cpp
   // 通用任务上下文模板
   template<typename Input, typename Output = void>
   class task_context {
   public:
       using input_type = Input;
       using output_type = Output;
       
       // 构造函数
       explicit task_context(Input&& input) : input_(std::forward<Input>(input)) {}
       
       // 获取输入参数
       const Input& input() const noexcept { return input_; }
       Input& input() noexcept { return input_; }
       
       // 设置输出结果（仅当 Output != void 时）
       template<typename T = Output>
       std::enable_if_t<!std::is_void_v<T>, void>
       set_output(T&& output) { output_ = std::forward<T>(output); }
       
       // 获取输出结果
       template<typename T = Output>
       std::enable_if_t<!std::is_void_v<T>, const T&>
       output() const { return output_; }
       
   private:
       Input input_;
       [[no_unique_address]] std::conditional_t<std::is_void_v<Output>, std::monostate, Output> output_;
   };
   
   // 特化：无输入无输出的任务
   template<>
   class task_context<void, void> {
   public:
       // 空的上下文，用于简单任务
   };
   ```

4. **ASIO co_spawn 协程调度**
   ```cpp
   // 使用原生 ASIO co_spawn
   asio::co_spawn(scheduler.get_executor(), 
       []() -> asio::awaitable<void> {
           co_await some_async_operation();
           co_return;
       }, 
       asio::detached);
   ```

5. **运行时动态任务调度 (🚀 新增特性)**
   ```cpp
   namespace co_task {
       // 运行时上下文类 (借鉴 Taskflow 的 Runtime 设计)
       class runtime {
       private:
           scheduler& sched_;
           std::vector<task_handle> spawned_tasks_;  // 跟踪创建的任务
           
       public:
           explicit runtime(scheduler& sched) : sched_(sched) {}
           
           // 动态调度已存在的任务 (立即执行)
           void schedule(task_handle& task);
           
           // 异步创建新任务并获取句柄
           template<typename F>
           task_handle async(F&& callable);
           
           // 静默异步创建 (不返回句柄)
           template<typename F>
           void silent_async(F&& callable);
           
           // 等待所有通过此runtime创建的任务完成
           void corun();
           
           // 获取关联的调度器
           scheduler& get_scheduler() noexcept { return sched_; }
           const scheduler& get_scheduler() const noexcept { return sched_; }
           
           // 查询统计信息
           std::size_t spawned_count() const noexcept { return spawned_tasks_.size(); }
       };
       
       // 支持运行时参数的任务创建
       class scheduler {
       public:
           // 创建带运行时上下文的任务
           template<typename F>
           task_handle defer_with_runtime(F&& callable);  // F: (runtime&) -> void
           
           // 运行带运行时上下文的任务
           template<typename F>
           void run_with_runtime(F&& callable);          // F: (runtime&) -> void
       };
   }
   
   // 使用示例1: 基础运行时任务调度
   auto scheduler = co_task::create_scheduler();
   
   auto dynamic_task = scheduler.defer_with_runtime([](co_task::runtime& rt) {
       std::cout << "主任务开始执行\n";
       
       // 运行时动态创建子任务
       auto sub_task1 = rt.async([]() {
           std::cout << "子任务1执行\n";
       });
       
       auto sub_task2 = rt.async([]() {
           std::cout << "子任务2执行\n"; 
       });
       
       // 立即调度子任务执行
       rt.schedule(sub_task1);
       rt.schedule(sub_task2);
       
       // 等待所有子任务完成
       rt.corun();
       
       std::cout << "主任务完成，共创建了 " << rt.spawned_count() << " 个子任务\n";
   });
   
   scheduler.run(std::move(dynamic_task));
   
   // 使用示例2: 递归任务分解 (类似分治算法)
   void quick_sort_task(co_task::runtime& rt, std::vector<int>& data, int left, int right) {
       if (left >= right) return;
       
       int pivot = partition(data, left, right);
       
       if (right - left > THRESHOLD) {
           // 数据量大，使用并行分治
           auto left_task = rt.async([&rt, &data, left, pivot]() {
               quick_sort_task(rt, data, left, pivot - 1);
           });
           
           auto right_task = rt.async([&rt, &data, pivot, right]() {
               quick_sort_task(rt, data, pivot + 1, right);
           });
           
           rt.schedule(left_task);
           rt.schedule(right_task);
           rt.corun();  // 等待子任务完成
       } else {
           // 数据量小，串行处理
           std::sort(data.begin() + left, data.begin() + right + 1);
       }
   }
   
   // 使用示例3: 动态工作负载分配
   auto load_balancer_task = scheduler.defer_with_runtime([](co_task::runtime& rt) {
       auto work_items = get_work_queue();
       
       for (const auto& item : work_items) {
           if (rt.get_scheduler().is_overloaded()) {
               // 调度器繁忙，延迟处理
               rt.silent_async([item]() {
                   std::this_thread::sleep_for(std::chrono::milliseconds(100));
                   process_work_item(item);
               });
           } else {
               // 调度器空闲，立即处理
               auto task = rt.async([item]() {
                   process_work_item(item);
               });
               rt.schedule(task);
           }
       }
       
       rt.corun();  // 等待所有工作项处理完成
   });
   ```

6. **task_context 使用示例**
   ```cpp
   // 示例1: 有输入有输出的任务
   using http_request_context = task_context<std::string, http_response>;
   
   auto scheduler = co_co_task::get_scheduler("network");
   
   // 创建上下文并执行任务
   auto ctx = std::make_shared<http_request_context>("https://api.example.com");
   scheduler.post([ctx]() {
       // 处理HTTP请求
       auto response = fetch_url(ctx->input());
       ctx->set_output(std::move(response));
   });
   
   // 示例2: 只有输入的任务
   using log_context = task_context<std::string>;
   
   auto log_ctx = std::make_shared<log_context>("Error occurred in module X");
   scheduler.post([log_ctx]() {
       write_log(log_ctx->input());
   });
   
   // 示例3: 协程中使用上下文
   using data_process_context = task_context<std::vector<int>, int>;
   
   auto process_ctx = std::make_shared<data_process_context>(std::vector<int>{1,2,3,4,5});
   asio::co_spawn(scheduler.get_executor(),
       [process_ctx]() -> asio::awaitable<void> {
           auto result = co_await async_calculate_sum(process_ctx->input());
           process_ctx->set_output(result);
           co_return;
       },
       asio::detached);
   ```

#### 高级功能
1. **执行器类型系统实际应用 (🚀 新增特性)**
   ```cpp
   // 应用场景1: CPU密集型计算任务链
   auto& cpu_exec = co_task::get_cpu_executor();
   
   auto math_task1 = cpu_exec.defer([](){
       return perform_heavy_computation_1();  // CPU密集型
   });
   
   auto math_task2 = cpu_exec.defer([](){
       return perform_heavy_computation_2();  // CPU密集型
   });
   
   // 建立依赖并在CPU执行器上运行
   math_task1.precede(math_task2);
   cpu_exec.run(std::move(math_task1), std::move(math_task2));
   
   // 应用场景2: I/O密集型任务链  
   auto& io_exec = co_task::get_io_executor();
   
   auto file_read = io_exec.defer([](){
       return read_large_file("input.txt");   // I/O密集型
   });
   
   auto network_send = io_exec.defer([](){ 
       return upload_to_server(data);        // 网络I/O
   });
   
   file_read.precede(network_send);
   io_exec.run(std::move(file_read), std::move(network_send));
   
   // 应用场景3: 跨执行器任务协作 (类似Folly的via模式)
   auto scheduler = co_task::create_scheduler();
   
   auto complex_pipeline = scheduler.defer([]() {
       // 在默认执行器开始
       auto input_data = load_input();
       return input_data;
   })
   .via(co_task::executor_type::cpu_bound, [](auto data) {
       // 切换到CPU执行器进行计算
       auto processed = heavy_compute(data);  
       return processed;
   })
   .via(co_task::executor_type::io_bound, [](auto result) {
       // 切换到I/O执行器进行存储
       save_to_database(result);
       return result;
   })
   .via(co_task::executor_type::realtime, [](auto final_result) {
       // 切换到实时执行器进行通知
       send_realtime_notification(final_result);
   });
   
   // 应用场景4: 高优先级实时任务
   auto& realtime_exec = co_task::get_realtime_executor();
   
   auto critical_task = realtime_exec.defer([](){
       // 关键实时任务 - 低延迟保证
       process_realtime_data();
   });
   
   realtime_exec.run(std::move(critical_task));
   
   // 应用场景5: 动态任务类型切换
   auto dynamic_scheduler = co_task::create_scheduler();
   
   if (is_compute_intensive) {
       // 运行时动态选择执行器类型
       auto task = dynamic_scheduler.via(co_task::executor_type::cpu_bound, compute_task);
   } else {
       auto task = dynamic_scheduler.via(co_task::executor_type::io_bound, io_task);  
   }
   
   // 应用场景6: 带优先级的任务调度
   auto high_priority_task = scheduler.via(
       co_task::executor_type::cpu_bound,
       co_task::executor_priority::high, 
       []() { critical_computation(); }
   );
   
   auto low_priority_task = scheduler.via(
       co_task::executor_type::cpu_bound,
       co_task::executor_priority::low,
       []() { background_cleanup(); }  
   );
   ```

2. **任务完成句柄系统 (🚀 新增特性)**
   ```cpp
   namespace co_task {
       // 任务完成句柄 (借鉴 TBB 的 task_completion_handle 设计)
       class task_completion_handle {
       private:
           std::shared_ptr<detail::task_state> state_;
           
       public:
           // 构造与析构
           task_completion_handle();
           task_completion_handle(const task_handle& handle);
           task_completion_handle(const task_completion_handle& other);
           task_completion_handle(task_completion_handle&& other) noexcept;
           ~task_completion_handle();
           
           // 赋值操作
           task_completion_handle& operator=(const task_completion_handle& other);
           task_completion_handle& operator=(task_completion_handle&& other) noexcept;
           task_completion_handle& operator=(const task_handle& handle);
           
           // 状态查询
           explicit operator bool() const noexcept;
           bool is_ready() const noexcept;
           bool is_cancelled() const noexcept;
           
           // 等待操作
           void wait();
           template<typename Rep, typename Period>
           bool wait_for(const std::chrono::duration<Rep, Period>& timeout_duration);
           
           // 比较操作
           bool operator==(const task_completion_handle& rhs) const noexcept;
           bool operator!=(const task_completion_handle& rhs) const noexcept;
           bool operator==(std::nullptr_t) const noexcept;
           bool operator!=(std::nullptr_t) const noexcept;
       };
       
       // 调度器增强 API - 支持完成句柄
       class scheduler {
       public:
           // 运行任务并返回完成句柄
           template<typename F>
           task_completion_handle run_with_handle(F&& callable);
           
           // 批量运行并返回完成句柄
           template<typename... Funcs>
           std::vector<task_completion_handle> run_with_handles(Funcs&&... callables);
           
           // 等待多个完成句柄
           static void wait_for_all(std::span<task_completion_handle> handles);
           static void wait_for_any(std::span<task_completion_handle> handles);
       };
       
       // 全局动态依赖管理函数 
       void add_dependency(task_handle& dependent_task, 
                          const task_completion_handle& dependency);
                          
       void add_dependencies(task_handle& dependent_task,
                            std::span<const task_completion_handle> dependencies);
       
       // 高级依赖操作 (支持运行时动态依赖)
       void set_task_order(const task_completion_handle& predecessor, task_handle& successor);
       void set_task_order(const task_completion_handle& predecessor, 
                          std::initializer_list<std::reference_wrapper<task_handle>> successors);
   }
   
   // 使用示例1: 基础完成句柄使用  
   auto scheduler = co_task::create_scheduler();
   
   // 运行任务并获取完成句柄
   auto handle1 = scheduler.run_with_handle([]() {
       std::cout << "第一个任务\n";
       std::this_thread::sleep_for(std::chrono::seconds(1));
   });
   
   auto handle2 = scheduler.run_with_handle([]() {
       std::cout << "第二个任务\n"; 
       std::this_thread::sleep_for(std::chrono::seconds(2));
   });
   
   // 创建依赖于前面任务的新任务
   auto dependent_task = scheduler.defer([]() {
       std::cout << "依赖任务执行\n";
   });
   
   // 动态添加依赖关系
   co_task::add_dependencies(dependent_task, {handle1, handle2});
   scheduler.run(std::move(dependent_task));
   
   // 等待特定任务完成
   handle1.wait();
   std::cout << "第一个任务已完成\n";
   
   // 使用示例2: 生产者-消费者模式
   auto producer_handle = scheduler.run_with_handle([]() {
       // 生产数据
       auto data = produce_data();
       store_in_shared_buffer(data);
       std::cout << "数据生产完成\n";
   });
   
   // 消费者任务依赖于生产者
   auto consumer_task = scheduler.defer([]() {
       auto data = load_from_shared_buffer();
       process_data(data);
       std::cout << "数据处理完成\n";
   });
   
   co_task::add_dependency(consumer_task, producer_handle);
   scheduler.run(std::move(consumer_task));
   
   // 使用示例3: 批量任务管理
   std::vector<co_task::task_completion_handle> batch_handles;
   
   for (int i = 0; i < 10; ++i) {
       auto handle = scheduler.run_with_handle([i]() {
           std::cout << "批量任务 " << i << " 执行中\n";
           compute_work_item(i);
       });
       batch_handles.push_back(std::move(handle));
   }
   
   // 等待所有批量任务完成
   co_task::scheduler::wait_for_all(batch_handles);
   std::cout << "所有批量任务已完成\n";
   
   // 使用示例4: 条件依赖和取消
   auto condition_task = scheduler.defer([]() {
       if (should_proceed()) {
           std::cout << "条件满足，继续执行\n";
       }
   });
   
   auto conditional_handle = scheduler.run_with_handle([&]() {
       check_conditions();
   });
   
   // 超时等待
   if (conditional_handle.wait_for(std::chrono::seconds(5))) {
       // 条件检查完成，运行条件任务
       co_task::add_dependency(condition_task, conditional_handle);
       scheduler.run(std::move(condition_task));
   } else {
       std::cout << "条件检查超时，跳过后续任务\n";
   }
   ```

3. **task_context 便利类型别名**
   ```cpp
   namespace co_task {
       // 常用类型别名
       template<typename T>
       using input_task = task_context<T, void>;           // 只有输入
       
       template<typename T>
       using output_task = task_context<void, T>;          // 只有输出
       
       template<typename In, typename Out>
       using io_task = task_context<In, Out>;              // 输入输出
       
       using simple_task = task_context<void, void>;       // 简单任务
       
       // 工厂函数
       template<typename Input>
       auto make_input_task(Input&& input) {
           return std::make_shared<input_task<std::decay_t<Input>>>(std::forward<Input>(input));
       }
       
       template<typename Input, typename Output>
       auto make_io_task(Input&& input) {
           return std::make_shared<io_task<std::decay_t<Input>, Output>>(std::forward<Input>(input));
       }
   }
   ```

2. **task_context 实际应用场景**
   ```cpp
   // 场景1: 数据库操作任务
   struct db_query_input {
       std::string sql;
       std::vector<std::string> params;
   };
   
   using db_task = co_task::io_task<db_query_input, db_result>;
   auto db_ctx = co_task::make_io_task<db_query_input, db_result>({"SELECT * FROM users WHERE id = ?", {"123"}});
   
   auto db_scheduler = co_task::get_scheduler("database");
   db_scheduler.post([db_ctx]() {
       auto result = execute_query(db_ctx->input().sql, db_ctx->input().params);
       db_ctx->set_output(std::move(result));
   });
   
   // 场景2: 文件处理任务
   auto file_ctx = co_task::make_input_task<std::string>("/path/to/file.txt");
   auto io_scheduler = co_task::get_scheduler("io");
   io_scheduler.post([file_ctx]() {
       process_file(file_ctx->input());
   });
   ```

3. **ASIO executor 访问**
   ```cpp
   auto scheduler = co_task::get_scheduler("my_module");
   auto executor = scheduler.get_executor();      // 获取 ASIO executor
   
   // 直接与其他 ASIO 组件集成
   asio::steady_timer timer(executor);
   asio::ip::tcp::socket socket(executor);
   ```

4. **线程安全的注册表和错误处理**
   ```cpp
   // 多线程环境下安全注册，带错误检查
   std::thread t1([](){ 
       std::error_code ec;
       bool success = co_task::register_scheduler(ec, "network", co_task::create_scheduler());
       if (!success) {
           std::cerr << "注册失败: " << ec.message() << std::endl;
       }
   });
   
   std::thread t2([](){ 
       // 等待注册完成
       while (!co_task::has_scheduler("network")) {
           std::this_thread::sleep_for(std::chrono::milliseconds(10));
       }
       auto scheduler = co_co_task::get_scheduler("network");
       asio::post(scheduler.get_executor(), work_function);
   });
   ```

3. **调度器生命周期管理**
   ```cpp
   // 启动调度器事件循环
   scheduler.run();                    // 阻塞运行
   scheduler.run_one();                // 执行一个任务
   scheduler.stop();                   // 停止调度器
   
   // 清理所有调度器（程序退出时）
   co_task::clear_all_schedulers();
   ```

4. **增强错误处理机制 (🚀 新增特性)**
   ```cpp
   namespace co_task {
       // 任务状态枚举 (借鉴 Folly 的状态管理)
       enum class task_status {
           pending,        // 等待执行
           running,        // 正在执行
           completed,      // 成功完成
           failed,         // 执行失败
           cancelled,      // 被取消
           timeout         // 执行超时
       };
       
       // 增强的任务结果类 (类似 Folly 的 Try)
       template<typename T>
       class task_result {
       private:
           std::variant<T, std::exception_ptr> result_;
           task_status status_;
           std::string error_message_;
           
       public:
           // 构造函数
           task_result(T&& value);
           task_result(std::exception_ptr ex);
           task_result(task_status status, std::string message = "");
           
           // 状态查询
           bool has_value() const noexcept;
           bool has_error() const noexcept;
           task_status status() const noexcept;
           const std::string& error_message() const noexcept;
           
           // 值访问 (异常安全)
           T& value();
           const T& value() const;
           T value_or_throw();
           template<typename U>
           T value_or(U&& default_value) const;
           
           // 异常访问
           std::exception_ptr error() const;
           
           // 转换操作
           template<typename F>
           auto map(F&& func) -> task_result<std::invoke_result_t<F, T>>;
           
           template<typename F>
           auto map_error(F&& func) -> task_result<T>;
       };
       
       // void 特化
       template<>
       class task_result<void> {
       private:
           std::optional<std::exception_ptr> error_;
           task_status status_;
           std::string error_message_;
           
       public:
           task_result() : status_(task_status::completed) {}
           task_result(std::exception_ptr ex);
           task_result(task_status status, std::string message = "");
           
           bool has_error() const noexcept { return error_.has_value(); }
           bool is_success() const noexcept { return !has_error(); }
           task_status status() const noexcept { return status_; }
           
           void value_or_throw();
           std::exception_ptr error() const { return error_.value_or(nullptr); }
       };
       
       // 异常安全的任务执行函数
       template<typename F>
       auto safe_defer(scheduler& sched, F&& func) -> task_handle;
       
       template<typename F>
       auto safe_run_with_result(scheduler& sched, F&& func) 
           -> task_completion_handle_with_result<std::invoke_result_t<F>>;
       
       // 批量任务异常处理
       template<typename Iterator>
       auto collect_all_safe(Iterator first, Iterator last) 
           -> task<std::vector<task_result<typename Iterator::value_type>>>;
           
       template<typename... Tasks>
       auto collect_all_safe(Tasks&&... tasks) 
           -> task<std::tuple<task_result<typename Tasks::value_type>...>>;
       
       // 超时处理
       template<typename F, typename Duration>
       auto run_with_timeout(scheduler& sched, F&& func, Duration timeout)
           -> task_completion_handle_with_result<std::invoke_result_t<F>>;
       
       // 重试机制
       struct retry_policy {
           std::size_t max_attempts = 3;
           std::chrono::milliseconds base_delay{100};
           double backoff_multiplier = 2.0;
           std::chrono::milliseconds max_delay{5000};
           
           template<typename ExceptionType>
           retry_policy& retry_on() {
               retryable_exceptions_.push_back(std::type_index(typeid(ExceptionType)));
               return *this;
           }
           
       private:
           std::vector<std::type_index> retryable_exceptions_;
       };
       
       template<typename F>
       auto run_with_retry(scheduler& sched, F&& func, retry_policy policy)
           -> task_completion_handle_with_result<std::invoke_result_t<F>>;
   }
   
   // 使用示例1: 基础异常安全任务
   auto scheduler = co_task::create_scheduler();
   
   auto safe_task = co_task::safe_defer(scheduler, []() -> int {
       if (should_fail()) {
           throw std::runtime_error("任务执行失败");
       }
       return 42;
   });
   
   // 获取带结果的完成句柄
   auto result_handle = co_task::safe_run_with_result(scheduler, []() {
       return risky_computation();
   });
   
   // 安全地获取结果
   auto result = result_handle.get_result();
   if (result.has_value()) {
       std::cout << "计算结果: " << result.value() << std::endl;
   } else {
       std::cout << "任务失败: " << result.error_message() << std::endl;
       if (result.status() == co_task::task_status::timeout) {
           std::cout << "任务执行超时" << std::endl;
       }
   }
   
   // 使用示例2: 批量任务异常处理
   std::vector<std::function<int()>> risky_tasks;
   for (int i = 0; i < 10; ++i) {
       risky_tasks.push_back([i]() -> int {
           if (i % 3 == 0) throw std::runtime_error("任务失败");
           return i * 2;
       });
   }
   
   auto batch_results = co_task::collect_all_safe(risky_tasks.begin(), risky_tasks.end());
   
   for (size_t i = 0; i < batch_results.size(); ++i) {
       const auto& result = batch_results[i];
       if (result.has_value()) {
           std::cout << "任务 " << i << " 成功: " << result.value() << std::endl;
       } else {
           std::cout << "任务 " << i << " 失败: " << result.error_message() << std::endl;
       }
   }
   
   // 使用示例3: 超时和重试机制
   auto timeout_task = co_task::run_with_timeout(scheduler, []() {
       // 可能很慢的操作
       std::this_thread::sleep_for(std::chrono::seconds(10));
       return compute_result();
   }, std::chrono::seconds(5));
   
   // 配置重试策略
   auto retry_policy = co_task::retry_policy{}
       .retry_on<std::runtime_error>()
       .retry_on<std::system_error>();
   retry_policy.max_attempts = 5;
   retry_policy.base_delay = std::chrono::milliseconds(200);
   
   auto retry_task = co_task::run_with_retry(scheduler, []() {
       return unreliable_network_call();
   }, retry_policy);
   
   // 使用示例4: 结果变换和错误处理
   auto transformed_result = result.map([](int value) {
       return std::to_string(value);  // int -> string
   }).map_error([](std::exception_ptr ex) {
       try { std::rethrow_exception(ex); }
       catch (const std::exception& e) {
           return std::runtime_error("转换失败: " + std::string(e.what()));
       }
   });
   ```

5. **调度器旁路优化 (🚀 新增特性)**
   ```cpp
   namespace co_task {
       // 任务返回提示枚举 (借鉴 TBB 设计)
       enum class task_return_hint {
           none,              // 无特殊提示，正常调度
           execute_next,      // 立即执行下一个任务，跳过调度队列
           continue_chain,    // 继续执行任务链，避免线程切换
           steal_disabled,    // 禁用工作窃取，保持在当前线程
           yield_thread,      // 让出当前线程，允许其他任务执行
           cache_hot          // 当前线程缓存热度高，优先本地执行
       };
       
       // 任务执行结果和提示包装器
       template<typename T = void>
       class task_execution_result {
       private:
           std::conditional_t<std::is_void_v<T>, std::monostate, T> value_;
           task_return_hint hint_;
           std::optional<task_handle> next_task_;
           
       public:
           // 构造函数
           task_execution_result() : hint_(task_return_hint::none) {}
           template<typename U = T, std::enable_if_t<!std::is_void_v<U>, int> = 0>
           task_execution_result(U&& value, task_return_hint hint = task_return_hint::none)
               : value_(std::forward<U>(value)), hint_(hint) {}
           task_execution_result(task_return_hint hint) : hint_(hint) {}
           
           // 设置下一个任务(用于直接链式执行)
           task_execution_result& then(task_handle next);
           task_execution_result& then_immediate(task_handle next);  // 立即执行提示
           
           // 访问器
           task_return_hint hint() const noexcept { return hint_; }
           const std::optional<task_handle>& next_task() const noexcept { return next_task_; }
           
           template<typename U = T>
           std::enable_if_t<!std::is_void_v<U>, const U&> value() const { return value_; }
           
           template<typename U = T>
           std::enable_if_t<!std::is_void_v<U>, U&> value() { return value_; }
       };
       
       // 带返回提示的任务函数类型
       template<typename F>
       concept returnable_task = requires(F f) {
           { f() } -> std::convertible_to<task_execution_result<>>;
       };
       
       // 调度器旁路执行器
       class bypass_executor {
       private:
           scheduler& base_scheduler_;
           std::atomic<bool> bypass_enabled_{true};
           thread_local static std::deque<task_handle> immediate_queue_;
           
       public:
           explicit bypass_executor(scheduler& sched) : base_scheduler_(sched) {}
           
           // 启用/禁用旁路优化
           void enable_bypass(bool enabled = true) noexcept { bypass_enabled_ = enabled; }
           bool is_bypass_enabled() const noexcept { return bypass_enabled_.load(); }
           
           // 带旁路优化的任务执行
           template<returnable_task F>
           void run_with_bypass(F&& func);
           
           template<returnable_task F>
           auto defer_with_bypass(F&& func) -> task_handle;
           
           // 内联任务链执行 (避免调度开销)
           template<typename... Tasks>
           void run_inline_chain(Tasks&&... tasks);
           
           // 批量旁路执行 (减少调度器调用)
           template<typename Iterator>
           void batch_execute(Iterator first, Iterator last, std::size_t batch_size = 16);
           
           // 获取基础调度器
           scheduler& base() noexcept { return base_scheduler_; }
           const scheduler& base() const noexcept { return base_scheduler_; }
       };
       
       // 调度器增强 API - 支持旁路优化
       class scheduler {
       public:
           // 创建旁路执行器
           bypass_executor create_bypass_executor();
           
           // 获取默认旁路执行器
           bypass_executor& get_bypass_executor();
           const bypass_executor& get_bypass_executor() const;
           
           // 旁路优化相关配置
           void set_inline_threshold(std::size_t threshold);       // 内联执行阈值
           void set_chain_length_limit(std::size_t limit);         // 任务链长度限制  
           void enable_work_steal_bypass(bool enabled = true);     // 工作窃取旁路
           
           // 快捷旁路任务创建
           template<returnable_task F>
           task_handle defer_bypass(F&& func) {
               return get_bypass_executor().defer_with_bypass(std::forward<F>(func));
           }
           
           template<returnable_task F>
           void run_bypass(F&& func) {
               get_bypass_executor().run_with_bypass(std::forward<F>(func));
           }
       };
       
       // 工厂函数 - 创建返回结果
       template<typename T>
       auto make_result(T&& value, task_return_hint hint = task_return_hint::none) {
           return task_execution_result<std::decay_t<T>>(std::forward<T>(value), hint);
       }
       
       auto make_void_result(task_return_hint hint = task_return_hint::none) {
           return task_execution_result<void>(hint);
       }
       
       // 任务链式构建器
       class task_chain_builder {
       private:
           std::vector<task_handle> chain_;
           task_return_hint chain_hint_ = task_return_hint::continue_chain;
           
       public:
           template<typename F>
           task_chain_builder& add(F&& func);
           
           template<returnable_task F>
           task_chain_builder& add_returnable(F&& func);
           
           task_chain_builder& set_hint(task_return_hint hint) {
               chain_hint_ = hint;
               return *this;
           }
           
           // 构建并返回任务链头
           task_handle build(scheduler& sched);
           
           // 清空构建器
           void clear() { chain_.clear(); }
           std::size_t size() const { return chain_.size(); }
       };
   }
   
   // 使用示例1: 基础旁路优化任务
   auto scheduler = co_task::create_scheduler();
   auto& bypass = scheduler.get_bypass_executor();
   
   // 返回执行提示的任务
   auto optimized_task = bypass.defer_with_bypass([]() {
       auto result = perform_quick_computation();
       
       if (result.needs_followup()) {
           // 提示调度器立即执行后续任务，避免重新调度
           return co_task::make_result(result, co_task::task_return_hint::execute_next);
       } else {
           // 当前线程缓存热度高，继续本地执行
           return co_task::make_result(result, co_task::task_return_hint::cache_hot);
       }
   });
   
   // 创建后续任务
   auto followup_task = scheduler.defer([]() {
       process_followup_work();
   });
   
   // 建立链式关系并运行
   optimized_task.precede(followup_task);
   scheduler.run(std::move(optimized_task), std::move(followup_task));
   
   // 使用示例2: 任务链式执行优化
   auto chain_task = bypass.defer_with_bypass([]() {
       // 第一阶段：数据加载
       auto data = load_data();
       
       // 如果数据小，继续在当前线程处理
       if (data.size() < 1000) {
           auto processed = process_small_data(data);
           return co_task::make_result(processed, co_task::task_return_hint::continue_chain)
                     .then_immediate(create_save_task(processed));
       } else {
           // 数据大，允许调度到其他线程
           return co_task::make_result(data, co_task::task_return_hint::yield_thread);
       }
   });
   
   // 使用示例3: 内联任务链优化 (避免调度开销)
   auto task1 = scheduler.defer([]() { 
       return co_task::make_void_result(co_task::task_return_hint::execute_next);
   });
   auto task2 = scheduler.defer([]() {
       return co_task::make_void_result(co_task::task_return_hint::execute_next); 
   });
   auto task3 = scheduler.defer([]() {
       return co_task::make_void_result(co_task::task_return_hint::none);
   });
   
   // 内联链式执行 - 减少3次调度到1次调度
   bypass.run_inline_chain(std::move(task1), std::move(task2), std::move(task3));
   
   // 使用示例4: 批量任务旁路执行
   std::vector<std::function<co_task::task_execution_result<int>()>> batch_tasks;
   for (int i = 0; i < 100; ++i) {
       batch_tasks.emplace_back([i]() {
           auto result = compute_item(i);
           
           // 计算密集型任务，保持在当前线程避免窃取
           if (is_cpu_intensive(result)) {
               return co_task::make_result(result, co_task::task_return_hint::steal_disabled);
           } else {
               return co_task::make_result(result, co_task::task_return_hint::none);
           }
       });
   }
   
   // 批量执行，减少调度开销
   bypass.batch_execute(batch_tasks.begin(), batch_tasks.end(), 8);  // 每批8个任务
   
   // 使用示例5: 任务链构建器使用
   auto chain_builder = co_task::task_chain_builder{}
       .set_hint(co_task::task_return_hint::continue_chain)
       .add([]() { 
           std::cout << "Pipeline stage 1\n"; 
       })
       .add_returnable([]() {
           std::cout << "Pipeline stage 2\n";
           return co_task::make_void_result(co_task::task_return_hint::execute_next);
       })
       .add([]() {
           std::cout << "Pipeline stage 3\n";
       });
   
   // 构建优化的任务链
   auto optimized_chain = chain_builder.build(scheduler);
   scheduler.run(std::move(optimized_chain));
   
   // 使用示例6: 动态调度优化决策
   auto adaptive_task = bypass.defer_with_bypass([]() {
       auto workload = analyze_current_workload();
       auto system_load = get_system_load();
       
       if (system_load.cpu_usage > 0.8) {
           // 系统负载高，让出线程
           return co_task::make_result(workload, co_task::task_return_hint::yield_thread);
       } else if (workload.is_sequential) {
           // 顺序工作负载，继续链式执行
           return co_task::make_result(workload, co_task::task_return_hint::continue_chain);
       } else if (workload.cache_sensitive) {
           // 缓存敏感，保持在当前线程
           return co_task::make_result(workload, co_task::task_return_hint::cache_hot);
       } else {
           // 一般情况，正常调度
           return co_task::make_result(workload, co_task::task_return_hint::none);
       }
   });
   
   // 使用示例7: 工作窃取控制
   auto critical_path_task = bypass.defer_with_bypass([]() {
       // 关键路径任务，禁用工作窃取以保证延迟
       auto result = perform_latency_critical_work();
       return co_task::make_result(result, co_task::task_return_hint::steal_disabled);
   });
   
   // 配置调度器旁路优化参数
   scheduler.set_inline_threshold(4);                    // 4个以下任务内联执行
   scheduler.set_chain_length_limit(16);                 // 最大任务链长度限制
   scheduler.enable_work_steal_bypass(true);             // 启用工作窃取旁路
   
   // 使用示例8: 高级性能优化组合
   class performance_optimized_pipeline {
   private:
       co_task::scheduler& scheduler_;
       co_task::bypass_executor& bypass_;
       
   public:
       performance_optimized_pipeline(co_task::scheduler& sched) 
           : scheduler_(sched), bypass_(sched.get_bypass_executor()) {}
       
       void run_optimized_pipeline(const std::vector<data_item>& items) {
           // 阶段1: 预处理 (CPU密集型，使用旁路优化)
           auto preprocess_results = std::make_shared<std::vector<processed_data>>();
           preprocess_results->reserve(items.size());
           
           for (const auto& item : items) {
               auto preprocess_task = bypass_.defer_with_bypass([item, preprocess_results]() {
                   auto processed = preprocess_item(item);
                   preprocess_results->push_back(processed);
                   
                   // 预处理完成，立即进行下一步
                   return co_task::make_void_result(co_task::task_return_hint::execute_next);
               });
           }
           
           // 阶段2: 批处理 (I/O密集型，允许线程切换)
           auto batch_task = scheduler_.defer([preprocess_results]() {
               batch_process(*preprocess_results);
               return co_task::make_void_result(co_task::task_return_hint::yield_thread);
           });
           
           // 阶段3: 后处理 (缓存敏感，保持线程局部性)
           auto postprocess_task = bypass_.defer_with_bypass([preprocess_results]() {
               for (const auto& data : *preprocess_results) {
                   postprocess_item(data);
               }
               return co_task::make_void_result(co_task::task_return_hint::cache_hot);
           });
           
           // 建立优化的执行流水线
           // 预处理任务们 -> 批处理 -> 后处理
           batch_task.succeed(preprocess_results->begin(), preprocess_results->end());
           postprocess_task.succeed(batch_task);
           
           // 运行整个优化流水线
           scheduler_.run(std::move(batch_task), std::move(postprocess_task));
           scheduler_.wait_all();
       }
   };
   ```

6. **协程集成优化 (🚀 新增特性)**
   ```cpp
   namespace co_task {
       // 协程任务类型和特性 (借鉴 Folly 的 coro 设计)
       template<typename T = void>
       using task = asio::awaitable<T>;
       
       // 协程调度器特化
       class coro_scheduler {
       private:
           scheduler base_scheduler_;
           asio::io_context& io_context_;
           
       public:
           explicit coro_scheduler(asio::io_context& ioc) : io_context_(ioc) {}
           
           // 协程任务创建和调度
           template<typename CoroFunc>
           requires std::invocable<CoroFunc> && requires { typename std::invoke_result_t<CoroFunc>::promise_type; }
           auto spawn(CoroFunc&& coro_func) -> task_handle;
           
           template<typename CoroFunc>
           auto spawn_detached(CoroFunc&& coro_func) -> void;
           
           // 协程任务链式调度
           template<typename CoroFunc>
           auto defer_coro(CoroFunc&& coro_func) -> task_handle;
           
           // 等待协程任务完成
           template<typename T>
           auto sync_wait(task<T>&& awaitable) -> T;
           
           // 批量协程调度
           template<typename Iterator>
           auto spawn_all(Iterator first, Iterator last) -> std::vector<task_completion_handle>;
           
           // 获取底层调度器和IO上下文
           scheduler& base() noexcept { return base_scheduler_; }
           asio::io_context& get_io_context() noexcept { return io_context_; }
           auto get_executor() { return io_context_.get_executor(); }
       };
       
       // 协程任务包装器 (优化内存分配和调度)
       template<typename T>
       class optimized_task {
       private:
           asio::awaitable<T> awaitable_;
           std::optional<executor_type> preferred_executor_;
           std::optional<executor_priority> priority_;
           
       public:
           template<typename Awaitable>
           optimized_task(Awaitable&& aw) : awaitable_(std::forward<Awaitable>(aw)) {}
           
           // 链式配置方法
           optimized_task& on(executor_type exec_type) {
               preferred_executor_ = exec_type;
               return *this;
           }
           
           optimized_task& with_priority(executor_priority prio) {
               priority_ = prio;
               return *this;
           }
           
           // 转换为标准 awaitable
           operator asio::awaitable<T>() && { return std::move(awaitable_); }
           
           // 访问器
           const std::optional<executor_type>& preferred_executor() const { return preferred_executor_; }
           const std::optional<executor_priority>& priority() const { return priority_; }
       };
       
       // 协程工厂函数
       template<typename F>
       auto make_task(F&& func) -> optimized_task<std::invoke_result_t<F>> {
           return optimized_task{[f = std::forward<F>(func)]() -> asio::awaitable<std::invoke_result_t<F>> {
               if constexpr (std::is_void_v<std::invoke_result_t<F>>) {
                   f();
                   co_return;
               } else {
                   co_return f();
               }
           }()};
       }
       
       // 协程同步原语 (借鉴 TBB 和 Folly 设计)
       class coro_mutex {
       private:
           struct awaiter;
           std::queue<std::coroutine_handle<>> waiters_;
           std::atomic<bool> locked_{false};
           
       public:
           auto lock() -> awaiter;
           void unlock();
           bool try_lock();
       };
       
       template<typename T>
       class coro_channel {
       private:
           std::queue<T> buffer_;
           std::queue<std::coroutine_handle<>> readers_;
           std::queue<std::coroutine_handle<>> writers_;
           std::size_t capacity_;
           mutable std::mutex mutex_;
           
       public:
           explicit coro_channel(std::size_t capacity = 0) : capacity_(capacity) {}
           
           auto send(T value) -> asio::awaitable<void>;
           auto receive() -> asio::awaitable<T>;
           auto try_send(const T& value) -> bool;
           auto try_receive() -> std::optional<T>;
           
           void close();
           bool is_closed() const;
           std::size_t size() const;
       };
       
       // 协程任务组 (类似 Taskflow 但支持协程)
       class coro_task_group {
       private:
           std::vector<asio::awaitable<void>> tasks_;
           coro_scheduler& scheduler_;
           
       public:
           explicit coro_task_group(coro_scheduler& sched) : scheduler_(sched) {}
           
           template<typename CoroFunc>
           coro_task_group& add(CoroFunc&& coro_func);
           
           template<typename CoroFunc>
           coro_task_group& add_with_priority(CoroFunc&& coro_func, executor_priority prio);
           
           // 等待所有任务完成
           auto wait_all() -> asio::awaitable<void>;
           
           // 等待任何一个任务完成
           auto wait_any() -> asio::awaitable<std::size_t>;  // 返回完成任务的索引
           
           // 清空任务组
           void clear() { tasks_.clear(); }
           std::size_t size() const { return tasks_.size(); }
       };
       
       // 协程错误处理 (扩展 task_result 支持协程)
       template<typename T>
       auto make_safe_task(std::function<asio::awaitable<T>()> coro_func) -> asio::awaitable<task_result<T>> {
           try {
               if constexpr (std::is_void_v<T>) {
                   co_await coro_func();
                   co_return task_result<void>{};
               } else {
                   auto result = co_await coro_func();
                   co_return task_result<T>{std::move(result)};
               }
           } catch (...) {
               co_return task_result<T>{std::current_exception()};
           }
       }
       
       // 超时支持的协程任务
       template<typename T, typename Duration>
       auto with_timeout(asio::awaitable<T> awaitable, Duration timeout) -> asio::awaitable<task_result<T>> {
           auto timer = asio::steady_timer{co_await asio::this_coro::executor, timeout};
           
           auto result = co_await asio::experimental::make_parallel_group(
               std::move(awaitable),
               timer.async_wait(asio::use_awaitable)
           ).async_wait(
               asio::experimental::wait_for_one(),
               asio::use_awaitable
           );
           
           if (result.index() == 0) {
               // 任务完成
               co_return task_result<T>{std::get<0>(result.values())};
           } else {
               // 超时
               co_return task_result<T>{task_status::timeout, "Task execution timeout"};
           }
       }
       
       // 协程调度器全局访问
       coro_scheduler& get_coro_scheduler(std::string_view name = "default");
       bool register_coro_scheduler(std::error_code& ec, std::string_view name, coro_scheduler&& sched);
   }
   
   // 使用示例1: 基础协程任务调度
   auto coro_sched = co_task::coro_scheduler{io_context};
   
   // 创建协程任务
   auto simple_coro = coro_sched.spawn([]() -> co_task::task<int> {
       std::cout << "协程任务开始执行\n";
       co_await asio::steady_timer{co_await asio::this_coro::executor, 
                                  std::chrono::seconds(1)}.async_wait(asio::use_awaitable);
       std::cout << "协程任务完成\n";
       co_return 42;
   });
   
   // 同步等待结果
   auto result = coro_sched.sync_wait(simple_coro);
   std::cout << "协程结果: " << result << std::endl;
   
   // 使用示例2: 协程任务链式配置
   auto optimized_coro = co_task::make_task([]() {
       return perform_cpu_intensive_work();
   }).on(co_task::executor_type::cpu_bound)
     .with_priority(co_task::executor_priority::high);
   
   auto handle = coro_sched.spawn(std::move(optimized_coro));
   
   // 使用示例3: 协程同步原语 - 互斥锁
   co_task::coro_mutex mutex;
   std::shared_ptr<int> shared_data = std::make_shared<int>(0);
   
   auto worker_coro = [&mutex, shared_data](int worker_id) -> co_task::task<void> {
       for (int i = 0; i < 10; ++i) {
           auto lock_awaiter = co_await mutex.lock();
           (*shared_data)++;
           std::cout << "Worker " << worker_id << " incremented to " << *shared_data << std::endl;
           mutex.unlock();
           
           // 短暂让出执行权
           co_await asio::post(co_await asio::this_coro::executor, asio::use_awaitable);
       }
   };
   
   // 启动多个协程工作者
   std::vector<co_task::task_completion_handle> workers;
   for (int i = 0; i < 4; ++i) {
       workers.push_back(coro_sched.spawn([&, i]() { return worker_coro(i); }));
   }
   
   // 等待所有工作者完成
   for (auto& worker : workers) {
       worker.wait();
   }
   
   // 使用示例4: 协程通道通信
   co_task::coro_channel<std::string> channel{10};  // 容量为10的缓冲通道
   
   auto producer = [&channel]() -> co_task::task<void> {
       for (int i = 0; i < 20; ++i) {
           std::string message = "Message " + std::to_string(i);
           co_await channel.send(std::move(message));
           std::cout << "Sent: Message " << i << std::endl;
       }
       channel.close();
   };
   
   auto consumer = [&channel]() -> co_task::task<void> {
       while (!channel.is_closed() || channel.size() > 0) {
           try {
               auto message = co_await channel.receive();
               std::cout << "Received: " << message << std::endl;
           } catch (const std::exception&) {
               break;  // 通道已关闭且为空
           }
       }
   };
   
   // 同时运行生产者和消费者
   auto prod_handle = coro_sched.spawn(producer);
   auto cons_handle = coro_sched.spawn(consumer);
   
   prod_handle.wait();
   cons_handle.wait();
   
   // 使用示例5: 协程任务组
   auto task_group = co_task::coro_task_group{coro_sched};
   
   // 添加多个协程任务
   task_group.add([]() -> co_task::task<void> {
       std::cout << "Task 1 开始\n";
       co_await asio::steady_timer{co_await asio::this_coro::executor, 
                                  std::chrono::milliseconds(100)}.async_wait(asio::use_awaitable);
       std::cout << "Task 1 完成\n";
   });
   
   task_group.add_with_priority([]() -> co_task::task<void> {
       std::cout << "高优先级 Task 2 开始\n";
       co_await asio::steady_timer{co_await asio::this_coro::executor,
                                  std::chrono::milliseconds(50)}.async_wait(asio::use_awaitable);
       std::cout << "高优先级 Task 2 完成\n";
   }, co_task::executor_priority::high);
   
   task_group.add([]() -> co_task::task<void> {
       std::cout << "Task 3 开始\n";
       co_await asio::steady_timer{co_await asio::this_coro::executor,
                                  std::chrono::milliseconds(150)}.async_wait(asio::use_awaitable);
       std::cout << "Task 3 完成\n";
   });
   
   // 等待所有任务完成
   coro_sched.sync_wait(task_group.wait_all());
   std::cout << "所有任务组任务完成\n";
   
   // 使用示例6: 协程错误处理和超时
   auto risky_coro = []() -> co_task::task<std::string> {
       // 模拟可能失败的异步操作
       co_await asio::steady_timer{co_await asio::this_coro::executor,
                                  std::chrono::seconds(2)}.async_wait(asio::use_awaitable);
       
       if (should_fail()) {
           throw std::runtime_error("协程执行失败");
       }
       
       co_return "协程执行成功";
   };
   
   // 安全执行带错误处理
   auto safe_result = coro_sched.sync_wait(co_task::make_safe_task<std::string>([&]() {
       return risky_coro();
   }));
   
   if (safe_result.has_value()) {
       std::cout << "协程结果: " << safe_result.value() << std::endl;
   } else {
       std::cout << "协程执行失败: " << safe_result.error_message() << std::endl;
   }
   
   // 带超时的协程执行
   auto timeout_result = coro_sched.sync_wait(co_task::with_timeout(
       risky_coro(), std::chrono::seconds(1)  // 1秒超时
   ));
   
   if (timeout_result.has_value()) {
       std::cout << "协程在超时前完成: " << timeout_result.value() << std::endl;
   } else if (timeout_result.status() == co_task::task_status::timeout) {
       std::cout << "协程执行超时" << std::endl;
   } else {
       std::cout << "协程执行出错: " << timeout_result.error_message() << std::endl;
   }
   
   // 使用示例7: 协程与常规任务混合调度
   auto mixed_scheduler = co_task::create_scheduler();
   auto& mixed_coro_sched = co_task::get_coro_scheduler("mixed");
   
   // 常规任务
   auto regular_task = mixed_scheduler.defer([]() {
       std::cout << "常规任务执行\n";
       return compute_something();
   });
   
   // 协程任务
   auto coro_task_handle = mixed_coro_sched.spawn([]() -> co_task::task<void> {
       std::cout << "协程任务开始\n";
       co_await asio::steady_timer{co_await asio::this_coro::executor,
                                  std::chrono::milliseconds(500)}.async_wait(asio::use_awaitable);
       std::cout << "协程任务完成\n";
   });
   
   // 建立依赖关系：常规任务完成后启动协程任务
   auto regular_completion = mixed_scheduler.run_with_handle([&]() {
       mixed_scheduler.run(std::move(regular_task));
   });
   
   // 协程任务等待常规任务完成
   mixed_coro_sched.spawn([regular_completion]() -> co_task::task<void> {
       // 等待常规任务完成
       while (!regular_completion.is_ready()) {
           co_await asio::steady_timer{co_await asio::this_coro::executor,
                                      std::chrono::milliseconds(10)}.async_wait(asio::use_awaitable);
       }
       
       std::cout << "常规任务完成，协程任务继续执行\n";
   });
   
   // 使用示例8: 高性能协程流水线
   class coro_pipeline {
   private:
       co_task::coro_scheduler& scheduler_;
       co_task::coro_channel<data_packet> input_channel_{100};
       co_task::coro_channel<processed_data> output_channel_{100};
       
   public:
       explicit coro_pipeline(co_task::coro_scheduler& sched) : scheduler_(sched) {}
       
       auto start_pipeline() -> co_task::task<void> {
           // 启动多个处理阶段的协程
           std::vector<co_task::task_completion_handle> workers;
           
           // Stage 1: 数据预处理 (CPU密集型)
           for (int i = 0; i < 4; ++i) {
               workers.push_back(scheduler_.spawn([this, i]() -> co_task::task<void> {
                   while (true) {
                       try {
                           auto packet = co_await input_channel_.receive();
                           auto processed = preprocess_data(packet);
                           co_await output_channel_.send(std::move(processed));
                       } catch (const std::exception&) {
                           break;  // 通道关闭
                       }
                   }
                   std::cout << "预处理worker " << i << " 完成\n";
               }));
           }
           
           // Stage 2: 数据后处理 (I/O密集型)
           workers.push_back(scheduler_.spawn([this]() -> co_task::task<void> {
               while (true) {
                   try {
                       auto data = co_await output_channel_.receive();
                       co_await save_to_database(data);
                   } catch (const std::exception&) {
                       break;
                   }
               }
               std::cout << "后处理worker完成\n";
           }));
           
           // 等待所有工作者完成
           for (auto& worker : workers) {
               worker.wait();
           }
           
           co_return;
       }
       
       auto feed_data(std::vector<data_packet> packets) -> co_task::task<void> {
           for (auto& packet : packets) {
               co_await input_channel_.send(std::move(packet));
           }
           input_channel_.close();
           co_return;
       }
       
   private:
       processed_data preprocess_data(const data_packet& packet) {
           // CPU密集型预处理
           return processed_data{packet};
       }
       
       auto save_to_database(const processed_data& data) -> co_task::task<void> {
           // I/O密集型数据库保存
           co_await asio::steady_timer{co_await asio::this_coro::executor,
                                      std::chrono::milliseconds(10)}.async_wait(asio::use_awaitable);
           // 模拟数据库保存
           co_return;
       }
   };
   
   // 使用流水线
   auto pipeline = coro_pipeline{coro_sched};
   
   auto pipeline_handle = coro_sched.spawn([&]() -> co_task::task<void> {
       co_return co_await pipeline.start_pipeline();
   });
   
   auto data_feeder = coro_sched.spawn([&]() -> co_task::task<void> {
       std::vector<data_packet> test_data;
       for (int i = 0; i < 1000; ++i) {
           test_data.emplace_back(data_packet{i});
       }
       co_return co_await pipeline.feed_data(std::move(test_data));
   });
   
   data_feeder.wait();
   pipeline_handle.wait();
   ```

7. **性能监控与诊断 (🚀 新增特性)**
   ```cpp
   namespace co_task {
       // 性能监控指标类型 (借鉴企业级监控系统设计)
       enum class metric_type {
           counter,        // 累计计数器 (如：任务完成数量)
           gauge,          // 瞬时值 (如：当前队列长度)
           histogram,      // 分布统计 (如：任务执行时间分布)
           timer          // 时间测量 (如：平均执行时间)
       };
       
       // 性能指标基础类
       class metric_base {
       protected:
           std::string name_;
           std::string description_;
           std::chrono::steady_clock::time_point created_time_;
           
       public:
           metric_base(std::string name, std::string desc)
               : name_(std::move(name)), description_(std::move(desc))
               , created_time_(std::chrono::steady_clock::now()) {}
           
           virtual ~metric_base() = default;
           virtual metric_type type() const = 0;
           virtual std::string to_string() const = 0;
           
           const std::string& name() const { return name_; }
           const std::string& description() const { return description_; }
           auto created_time() const { return created_time_; }
       };
       
       // 计数器指标
       class counter_metric : public metric_base {
       private:
           std::atomic<std::uint64_t> value_{0};
           
       public:
           counter_metric(std::string name, std::string desc)
               : metric_base(std::move(name), std::move(desc)) {}
           
           void increment(std::uint64_t delta = 1) { value_ += delta; }
           void reset() { value_ = 0; }
           std::uint64_t get() const { return value_.load(); }
           
           metric_type type() const override { return metric_type::counter; }
           std::string to_string() const override {
               return name_ + ": " + std::to_string(get());
           }
       };
       
       // 仪表盘指标 (瞬时值)
       class gauge_metric : public metric_base {
       private:
           std::atomic<double> value_{0.0};
           
       public:
           gauge_metric(std::string name, std::string desc)
               : metric_base(std::move(name), std::move(desc)) {}
           
           void set(double val) { value_ = val; }
           void increment(double delta = 1.0) { value_ += delta; }
           void decrement(double delta = 1.0) { value_ -= delta; }
           double get() const { return value_.load(); }
           
           metric_type type() const override { return metric_type::gauge; }
           std::string to_string() const override {
               return name_ + ": " + std::to_string(get());
           }
       };
       
       // 直方图指标 (分布统计)
       class histogram_metric : public metric_base {
       private:
           struct bucket_info {
               double upper_bound;
               std::atomic<std::uint64_t> count{0};
           };
           
           std::vector<bucket_info> buckets_;
           std::atomic<std::uint64_t> total_count_{0};
           std::atomic<double> sum_{0.0};
           mutable std::shared_mutex mutex_;
           
       public:
           histogram_metric(std::string name, std::string desc, std::vector<double> bucket_bounds)
               : metric_base(std::move(name), std::move(desc)) {
               buckets_.reserve(bucket_bounds.size() + 1);
               for (double bound : bucket_bounds) {
                   buckets_.push_back({bound, {}});
               }
               // 添加 +∞ 桶
               buckets_.push_back({std::numeric_limits<double>::infinity(), {}});
           }
           
           void observe(double value) {
               total_count_++;
               sum_ += value;
               
               std::shared_lock lock(mutex_);
               for (auto& bucket : buckets_) {
                   if (value <= bucket.upper_bound) {
                       bucket.count++;
                   }
               }
           }
           
           std::uint64_t total_count() const { return total_count_.load(); }
           double sum() const { return sum_.load(); }
           double mean() const { 
               auto count = total_count();
               return count > 0 ? sum() / count : 0.0; 
           }
           
           std::vector<std::pair<double, std::uint64_t>> get_buckets() const {
               std::shared_lock lock(mutex_);
               std::vector<std::pair<double, std::uint64_t>> result;
               for (const auto& bucket : buckets_) {
                   result.emplace_back(bucket.upper_bound, bucket.count.load());
               }
               return result;
           }
           
           metric_type type() const override { return metric_type::histogram; }
           std::string to_string() const override {
               return name_ + ": count=" + std::to_string(total_count()) + 
                      ", mean=" + std::to_string(mean());
           }
       };
       
       // 定时器指标 (特殊的直方图)
       class timer_metric : public histogram_metric {
       private:
           using duration_type = std::chrono::duration<double>;
           
       public:
           timer_metric(std::string name, std::string desc)
               : histogram_metric(std::move(name), std::move(desc), 
                                {0.001, 0.005, 0.01, 0.025, 0.05, 0.1, 0.25, 0.5, 1.0, 2.5, 5.0, 10.0}) {}
           
           template<typename F>
           auto time(F&& func) -> std::invoke_result_t<F> {
               auto start = std::chrono::steady_clock::now();
               
               if constexpr (std::is_void_v<std::invoke_result_t<F>>) {
                   func();
                   auto duration = std::chrono::steady_clock::now() - start;
                   observe(std::chrono::duration_cast<duration_type>(duration).count());
               } else {
                   auto result = func();
                   auto duration = std::chrono::steady_clock::now() - start;
                   observe(std::chrono::duration_cast<duration_type>(duration).count());
                   return result;
               }
           }
           
           class timer_scope {
           private:
               timer_metric& timer_;
               std::chrono::steady_clock::time_point start_;
               
           public:
               explicit timer_scope(timer_metric& timer) 
                   : timer_(timer), start_(std::chrono::steady_clock::now()) {}
               
               ~timer_scope() {
                   auto duration = std::chrono::steady_clock::now() - start_;
                   timer_.observe(std::chrono::duration_cast<duration_type>(duration).count());
               }
           };
           
           timer_scope start_timer() { return timer_scope(*this); }
           
           metric_type type() const override { return metric_type::timer; }
       };
       
       // 指标注册表和管理器
       class metrics_registry {
       private:
           std::unordered_map<std::string, std::unique_ptr<metric_base>> metrics_;
           mutable std::shared_mutex mutex_;
           
       public:
           template<typename MetricType, typename... Args>
           MetricType& register_metric(const std::string& name, Args&&... args) {
               std::unique_lock lock(mutex_);
               
               auto it = metrics_.find(name);
               if (it != metrics_.end()) {
                   // 已存在，返回现有指标
                   return static_cast<MetricType&>(*it->second);
               }
               
               auto metric = std::make_unique<MetricType>(name, std::forward<Args>(args)...);
               auto& result = *metric;
               metrics_[name] = std::move(metric);
               return result;
           }
           
           metric_base* get_metric(const std::string& name) const {
               std::shared_lock lock(mutex_);
               auto it = metrics_.find(name);
               return it != metrics_.end() ? it->second.get() : nullptr;
           }
           
           std::vector<std::string> get_metric_names() const {
               std::shared_lock lock(mutex_);
               std::vector<std::string> names;
               names.reserve(metrics_.size());
               for (const auto& [name, _] : metrics_) {
                   names.push_back(name);
               }
               return names;
           }
           
           void clear() {
               std::unique_lock lock(mutex_);
               metrics_.clear();
           }
           
           std::string dump_all_metrics() const {
               std::shared_lock lock(mutex_);
               std::ostringstream oss;
               oss << "=== Metrics Report ===\n";
               for (const auto& [name, metric] : metrics_) {
                   oss << metric->to_string() << "\n";
               }
               return oss.str();
           }
       };
       
       // 任务调度器性能监控增强
       class monitored_scheduler {
       private:
           scheduler base_scheduler_;
           metrics_registry& registry_;
           
           // 预定义指标
           counter_metric& tasks_submitted_;
           counter_metric& tasks_completed_;
           counter_metric& tasks_failed_;
           gauge_metric& tasks_queued_;
           gauge_metric& active_threads_;
           timer_metric& task_execution_time_;
           histogram_metric& queue_wait_time_;
           
       public:
           explicit monitored_scheduler(metrics_registry& reg)
               : registry_(reg)
               , tasks_submitted_(reg.register_metric<counter_metric>("tasks_submitted", "Total submitted tasks"))
               , tasks_completed_(reg.register_metric<counter_metric>("tasks_completed", "Total completed tasks"))
               , tasks_failed_(reg.register_metric<counter_metric>("tasks_failed", "Total failed tasks"))
               , tasks_queued_(reg.register_metric<gauge_metric>("tasks_queued", "Current queued tasks"))
               , active_threads_(reg.register_metric<gauge_metric>("active_threads", "Active worker threads"))
               , task_execution_time_(reg.register_metric<timer_metric>("task_execution_time", "Task execution time"))
               , queue_wait_time_(reg.register_metric<histogram_metric>("queue_wait_time", "Queue wait time",
                                 std::vector<double>{0.001, 0.01, 0.1, 1.0, 10.0})) {}
           
           // 监控增强的任务提交
           template<typename F>
           task_handle defer_monitored(F&& func) {
               tasks_submitted_.increment();
               tasks_queued_.increment();
               
               auto submit_time = std::chrono::steady_clock::now();
               
               return base_scheduler_.defer([this, func = std::forward<F>(func), submit_time]() mutable {
                   // 测量队列等待时间
                   auto start_time = std::chrono::steady_clock::now();
                   auto wait_duration = start_time - submit_time;
                   queue_wait_time_.observe(std::chrono::duration<double>(wait_duration).count());
                   
                   // 任务开始执行
                   tasks_queued_.decrement();
                   active_threads_.increment();
                   
                   // 测量执行时间
                   auto timer_scope = task_execution_time_.start_timer();
                   
                   try {
                       if constexpr (std::is_void_v<std::invoke_result_t<F>>) {
                           func();
                           tasks_completed_.increment();
                       } else {
                           auto result = func();
                           tasks_completed_.increment();
                           return result;
                       }
                   } catch (...) {
                       tasks_failed_.increment();
                       active_threads_.decrement();
                       throw;
                   }
                   
                   active_threads_.decrement();
               });
           }
           
           // 获取基础调度器
           scheduler& base() { return base_scheduler_; }
           const scheduler& base() const { return base_scheduler_; }
           
           // 获取指标注册表
           metrics_registry& metrics() { return registry_; }
           const metrics_registry& metrics() const { return registry_; }
           
           // 性能报告生成
           std::string generate_performance_report() const {
               std::ostringstream report;
               report << "=== Scheduler Performance Report ===\n";
               report << "Tasks Submitted: " << tasks_submitted_.get() << "\n";
               report << "Tasks Completed: " << tasks_completed_.get() << "\n";
               report << "Tasks Failed: " << tasks_failed_.get() << "\n";
               report << "Success Rate: " << 
                         (tasks_submitted_.get() > 0 ? 
                          100.0 * tasks_completed_.get() / tasks_submitted_.get() : 0.0) << "%\n";
               report << "Currently Queued: " << tasks_queued_.get() << "\n";
               report << "Active Threads: " << active_threads_.get() << "\n";
               report << "Avg Execution Time: " << task_execution_time_.mean() << "s\n";
               report << "Avg Queue Wait Time: " << queue_wait_time_.mean() << "s\n";
               return report.str();
           }
       };
       
       // 系统资源监控
       class system_monitor {
       private:
           metrics_registry& registry_;
           gauge_metric& cpu_usage_;
           gauge_metric& memory_usage_;
           gauge_metric& thread_count_;
           std::atomic<bool> monitoring_{false};
           std::thread monitor_thread_;
           
       public:
           explicit system_monitor(metrics_registry& reg)
               : registry_(reg)
               , cpu_usage_(reg.register_metric<gauge_metric>("system_cpu_usage", "System CPU usage %"))
               , memory_usage_(reg.register_metric<gauge_metric>("system_memory_usage", "System memory usage MB"))
               , thread_count_(reg.register_metric<gauge_metric>("system_thread_count", "Active thread count")) {}
           
           void start_monitoring(std::chrono::milliseconds interval = std::chrono::milliseconds(1000)) {
               if (monitoring_.exchange(true)) {
                   return; // 已在监控中
               }
               
               monitor_thread_ = std::thread([this, interval]() {
                   while (monitoring_) {
                       update_system_metrics();
                       std::this_thread::sleep_for(interval);
                   }
               });
           }
           
           void stop_monitoring() {
               monitoring_ = false;
               if (monitor_thread_.joinable()) {
                   monitor_thread_.join();
               }
           }
           
           ~system_monitor() {
               stop_monitoring();
           }
           
       private:
           void update_system_metrics() {
               // CPU使用率 (简化实现)
               cpu_usage_.set(get_cpu_usage_percentage());
               
               // 内存使用 (简化实现)
               memory_usage_.set(get_memory_usage_mb());
               
               // 线程数量
               thread_count_.set(get_active_thread_count());
           }
           
           double get_cpu_usage_percentage() const {
               // 简化实现 - 实际应该读取 /proc/stat 或使用系统API
               return 0.0; // 占位实现
           }
           
           double get_memory_usage_mb() const {
               // 简化实现 - 实际应该读取 /proc/meminfo 或使用系统API
               return 0.0; // 占位实现
           }
           
           double get_active_thread_count() const {
               // 简化实现 - 实际应该使用系统API
               return 0.0; // 占位实现
           }
       };
       
       // 全局监控管理器
       class global_monitor {
       private:
           static inline std::unique_ptr<metrics_registry> global_registry_;
           static inline std::unique_ptr<system_monitor> global_system_monitor_;
           static inline std::mutex init_mutex_;
           
       public:
           static metrics_registry& get_global_registry() {
               std::lock_guard lock(init_mutex_);
               if (!global_registry_) {
                   global_registry_ = std::make_unique<metrics_registry>();
                   global_system_monitor_ = std::make_unique<system_monitor>(*global_registry_);
                   global_system_monitor_->start_monitoring();
               }
               return *global_registry_;
           }
           
           static system_monitor& get_system_monitor() {
               get_global_registry(); // 确保初始化
               return *global_system_monitor_;
           }
           
           static std::string generate_global_report() {
               return get_global_registry().dump_all_metrics();
           }
           
           static void shutdown() {
               std::lock_guard lock(init_mutex_);
               global_system_monitor_.reset();
               global_registry_.reset();
           }
       };
       
       // 便利宏和函数
       #define MEASURE_TASK_TIME(timer, code) do { auto _scope = (timer).start_timer(); code; } while(0)
       
       template<typename F>
       auto measure_execution_time(const std::string& name, F&& func) -> std::invoke_result_t<F> {
           auto& timer = global_monitor::get_global_registry()
               .register_metric<timer_metric>(name, "Measured execution time");
           return timer.time(std::forward<F>(func));
       }
   }
   
   // 使用示例1: 基础性能监控
   auto& registry = co_task::global_monitor::get_global_registry();
   auto monitored_scheduler = co_task::monitored_scheduler{registry};
   
   // 提交监控任务
   for (int i = 0; i < 100; ++i) {
       monitored_scheduler.defer_monitored([i]() {
           // 模拟不同长度的任务
           std::this_thread::sleep_for(std::chrono::milliseconds(10 + (i % 50)));
           
           if (i % 20 == 0) {
               throw std::runtime_error("Simulated task failure");
           }
           
           return i * 2;
       });
   }
   
   // 等待任务完成并生成报告
   std::this_thread::sleep_for(std::chrono::seconds(5));
   std::cout << monitored_scheduler.generate_performance_report() << std::endl;
   
   // 使用示例2: 自定义指标收集
   auto& custom_counter = registry.register_metric<co_task::counter_metric>(
       "custom_operations", "Number of custom operations performed");
   
   auto& response_time = registry.register_metric<co_task::histogram_metric>(
       "api_response_time", "API response time distribution",
       std::vector<double>{0.1, 0.5, 1.0, 2.0, 5.0});
   
   // 模拟API调用监控
   for (int i = 0; i < 50; ++i) {
       auto start = std::chrono::steady_clock::now();
       
       // 模拟API处理
       std::this_thread::sleep_for(std::chrono::milliseconds(100 + (rand() % 1000)));
       
       auto end = std::chrono::steady_clock::now();
       auto duration = std::chrono::duration<double>(end - start).count();
       
       custom_counter.increment();
       response_time.observe(duration);
   }
   
   std::cout << "Custom Operations: " << custom_counter.get() << std::endl;
   std::cout << "Avg Response Time: " << response_time.mean() << "s" << std::endl;
   
   // 使用示例3: 定时器指标使用
   auto& processing_timer = registry.register_metric<co_task::timer_metric>(
       "data_processing_time", "Time spent processing data");
   
   // 方式1: 使用作用域计时器
   {
       auto timer_scope = processing_timer.start_timer();
       // 执行需要计时的操作
       complex_data_processing();
   } // 析构时自动记录时间
   
   // 方式2: 使用lambda包装
   auto result = processing_timer.time([]() {
       return another_complex_operation();
   });
   
   // 方式3: 使用便利函数
   auto measured_result = co_task::measure_execution_time("one_time_operation", []() {
       return expensive_computation();
   });
   
   // 使用示例4: 实时监控面板模拟
   class monitoring_dashboard {
   private:
       co_task::metrics_registry& registry_;
       std::atomic<bool> running_{true};
       std::thread dashboard_thread_;
       
   public:
       explicit monitoring_dashboard(co_task::metrics_registry& reg) : registry_(reg) {
           dashboard_thread_ = std::thread([this]() {
               while (running_) {
                   print_dashboard();
                   std::this_thread::sleep_for(std::chrono::seconds(5));
               }
           });
       }
       
       ~monitoring_dashboard() {
           running_ = false;
           if (dashboard_thread_.joinable()) {
               dashboard_thread_.join();
           }
       }
       
   private:
       void print_dashboard() {
           // 清屏 (简化)
           std::cout << "\033[2J\033[H";
           std::cout << "=== Real-time Monitoring Dashboard ===" << std::endl;
           std::cout << "Timestamp: " << std::chrono::system_clock::now().time_since_epoch().count() << std::endl;
           std::cout << registry_.dump_all_metrics() << std::endl;
           std::cout << "========================================" << std::endl;
       }
   };
   
   // 启动实时监控面板
   auto dashboard = monitoring_dashboard{registry};
   
   // 使用示例5: 性能基准测试
   void run_performance_benchmark() {
       auto& registry = co_task::global_monitor::get_global_registry();
       auto scheduler = co_task::monitored_scheduler{registry};
       
       // 基准测试配置
       const int num_tasks = 10000;
       const int num_threads = std::thread::hardware_concurrency();
       
       std::cout << "开始性能基准测试..." << std::endl;
       std::cout << "任务数量: " << num_tasks << std::endl;
       std::cout << "线程数量: " << num_threads << std::endl;
       
       auto benchmark_start = std::chrono::steady_clock::now();
       
       // 提交基准测试任务
       std::vector<co_task::task_completion_handle> task_handles;
       for (int i = 0; i < num_tasks; ++i) {
           auto handle = scheduler.base().run_with_handle([i]() {
               // 模拟计算密集型任务
               volatile double result = 0.0;
               for (int j = 0; j < 1000; ++j) {
                   result += std::sin(i * j) * std::cos(i + j);
               }
               return result;
           });
           task_handles.push_back(std::move(handle));
       }
       
       // 等待所有任务完成
       for (auto& handle : task_handles) {
           handle.wait();
       }
       
       auto benchmark_end = std::chrono::steady_clock::now();
       auto total_duration = std::chrono::duration<double>(benchmark_end - benchmark_start);
       
       std::cout << "\n=== 基准测试结果 ===" << std::endl;
       std::cout << "总耗时: " << total_duration.count() << " 秒" << std::endl;
       std::cout << "吞吐量: " << (num_tasks / total_duration.count()) << " 任务/秒" << std::endl;
       std::cout << scheduler.generate_performance_report() << std::endl;
   }
   
   // 使用示例6: 内存分配监控 (高级功能)
   class memory_tracker {
   private:
       co_task::counter_metric& allocations_;
       co_task::counter_metric& deallocations_;
       co_task::gauge_metric& current_usage_;
       
   public:
       explicit memory_tracker(co_task::metrics_registry& reg)
           : allocations_(reg.register_metric<co_task::counter_metric>("memory_allocations", "Total memory allocations"))
           , deallocations_(reg.register_metric<co_task::counter_metric>("memory_deallocations", "Total memory deallocations"))
           , current_usage_(reg.register_metric<co_task::gauge_metric>("memory_current_usage", "Current memory usage in bytes")) {}
       
       void track_allocation(std::size_t size) {
           allocations_.increment();
           current_usage_.increment(size);
       }
       
       void track_deallocation(std::size_t size) {
           deallocations_.increment();
           current_usage_.decrement(size);
       }
   };
   
   // 使用示例7: 异常和错误监控
   class error_monitor {
   private:
       co_task::metrics_registry& registry_;
       std::unordered_map<std::string, std::unique_ptr<co_task::counter_metric>> error_counters_;
       mutable std::mutex mutex_;
       
   public:
       explicit error_monitor(co_task::metrics_registry& reg) : registry_(reg) {}
       
       void record_error(const std::string& error_type) {
           std::lock_guard lock(mutex_);
           
           auto it = error_counters_.find(error_type);
           if (it == error_counters_.end()) {
               auto counter = std::make_unique<co_task::counter_metric>(
                   "error_" + error_type, "Count of " + error_type + " errors");
               error_counters_[error_type] = std::move(counter);
           }
           
           error_counters_[error_type]->increment();
       }
       
       std::string generate_error_report() const {
           std::lock_guard lock(mutex_);
           std::ostringstream report;
           report << "=== Error Report ===\n";
           for (const auto& [type, counter] : error_counters_) {
               report << type << ": " << counter->get() << " errors\n";
           }
           return report.str();
       }
   };
   
   // 使用示例8: 完整监控解决方案集成
   class comprehensive_monitoring_solution {
   private:
       co_task::metrics_registry registry_;
       co_task::monitored_scheduler scheduler_;
       co_task::system_monitor system_monitor_;
       memory_tracker memory_tracker_;
       error_monitor error_monitor_;
       
   public:
       comprehensive_monitoring_solution()
           : scheduler_(registry_)
           , system_monitor_(registry_)
           , memory_tracker_(registry_)
           , error_monitor_(registry_) {
           
           // 启动系统监控
           system_monitor_.start_monitoring(std::chrono::milliseconds(500));
       }
       
       co_task::monitored_scheduler& get_scheduler() { return scheduler_; }
       
       void generate_comprehensive_report() const {
           std::cout << "=== 综合监控报告 ===" << std::endl;
           std::cout << scheduler_.generate_performance_report() << std::endl;
           std::cout << error_monitor_.generate_error_report() << std::endl;
           std::cout << registry_.dump_all_metrics() << std::endl;
       }
       
       void export_metrics_to_file(const std::string& filename) const {
           std::ofstream file(filename);
           if (file.is_open()) {
               file << "# Metrics Export - " << std::time(nullptr) << std::endl;
               file << registry_.dump_all_metrics() << std::endl;
           }
       }
   };
   
   // 最终使用示例
   void demonstrate_full_monitoring() {
       auto monitoring = comprehensive_monitoring_solution{};
       
       // 运行一些任务
       for (int i = 0; i < 1000; ++i) {
           monitoring.get_scheduler().defer_monitored([i]() {
               if (i % 100 == 0) {
                   // 模拟偶发错误
                   throw std::runtime_error("Simulated error");
               }
               return std::sqrt(i) * std::log(i + 1);
           });
       }
       
       // 等待任务完成
       std::this_thread::sleep_for(std::chrono::seconds(10));
       
       // 生成并输出完整报告
       monitoring.generate_comprehensive_report();
       
       // 导出指标到文件
       monitoring.export_metrics_to_file("metrics_report.txt");
   }
   ```

### Non-Functional Requirements

#### 性能期望
- **零线程开销**: 基于 ASIO，无额外线程创建成本
- **极低内存占用**: 调度器对象 < 64 bytes，注册表查找 < 100ns
- **高效参数传递**: 使用 string_view，避免字符串拷贝开销
- **接近原生性能**: 基于成熟 ASIO，调度开销接近原生 ASIO
- **高效注册表**: 基于 hash map，查找复杂度 O(1)
- **最小锁竞争**: 注册表仅在注册/注销时加锁，查找无锁

#### 安全性要求
- **内存安全**: 支持 RAII，自动资源管理
- **异常安全**: 任务异常不影响调度器稳定性
- **线程安全**: 注册表操作线程安全，调度器本身基于 ASIO 线程模型
- **名称唯一性**: 强制调度器名称唯一，避免管理冲突

#### 可扩展性需求
- **多核扩展**: 支持 1-128 核心的线性性能扩展
- **内存扩展**: 支持千万级任务队列
- **NUMA 感知**: 自动检测和优化 NUMA 拓扑

## Success Criteria

### 可衡量结果
1. **API 简洁性**: 90% 的使用场景只需要 3 行代码以内
2. **错误处理完备性**: 所有注册失败场景都有对应错误码
3. **学习成本**: ASIO 开发者 10 分钟内掌握基本用法
4. **性能基准**: 
   - 调度器查找性能 < 100ns (O(1) hash查找)
   - 注册表锁竞争 < 1% 时间
   - 基于成熟 ASIO，调度性能与原生 ASIO 相当

### 关键指标和 KPI
- **开发者满意度**: > 4.5/5.0（基于 API 易用性调研）
- **名称冲突处理**: 100% 冲突场景都能正确返回错误码
- **线程安全**: 0 个并发注册导致的数据竞争
- **ASIO 兼容性**: 100% 兼容现有 ASIO 组件和工具链

## Constraints & Assumptions

### 技术限制
- **C++ 版本**: 最低 C++20，推荐 C++23
- **编译器支持**: GCC 11+, Clang 13+, MSVC 2022+
- **平台支持**: Linux, Windows, macOS
- **架构支持**: x86_64, ARM64

### 时间约束
- **MVP 版本**: 2 个月内完成核心 API
- **完整版本**: 4 个月内包含所有高级功能
- **性能优化**: 6 个月内达到性能目标

### 资源限制
- **开发团队**: 2-3 名 C++ 高级工程师
- **测试资源**: 多种硬件配置的测试环境
- **文档资源**: 1 名技术写作专家

## Out of Scope

### 明确不构建的功能
1. **分布式调度**: 不支持跨进程/跨机器的任务调度
2. **GUI 工具**: 不提供可视化任务监控界面
3. **持久化**: 不支持任务状态的持久化存储
4. **网络 I/O**: 不内置网络相关的异步 I/O 功能
5. **数据库集成**: 不提供数据库相关的任务调度
6. **容器编排**: 不支持 Docker/Kubernetes 集成

### 延期功能
- **GPU 调度**: 第一版本不支持 CUDA/OpenCL 任务
- **实时调度**: 不支持硬实时保证
- **调试工具**: 高级调试和分析工具延后开发

## Dependencies

### 外部依赖
1. **ASIO 库**: Boost.ASIO 或 standalone ASIO
2. **C++ 标准库**: std::error_code, std::unordered_map, std::mutex, std::string_view
3. **编译器特性**: C++17 (string_view), C++20 协程支持（用于 co_spawn）
4. **API 设计**:
   ```cpp
   namespace co_task {
       // 高效的 string_view 参数
       bool register_scheduler(std::error_code& ec, std::string_view name, scheduler scheduler);
       scheduler get_scheduler(std::string_view name);
       bool has_scheduler(std::string_view name);
       bool unregister_scheduler(std::string_view name);
       
       enum class error_code {
           success = 0,
           scheduler_name_exists,      // 调度器名称已存在
           scheduler_not_found,        // 调度器未找到
           invalid_scheduler_name,     // 无效的调度器名称
           registration_failed         // 注册失败
       };
   }
   ```

### 内部团队依赖
1. **核心架构团队**: 提供线程池和内存管理基础设施
2. **性能团队**: 提供基准测试和优化指导
3. **文档团队**: 提供 API 文档和使用指南
4. **测试团队**: 提供多平台兼容性测试

### 技术依赖决策
- **Header-Only**: 优先选择 header-only 设计，简化集成
- **最小依赖**: 仅依赖 C++ 标准库，避免第三方库依赖
- **模块化**: 支持 C++20 modules（可选）

## API 设计参考

### 借鉴 Taskflow 的简洁性
```cpp
// Taskflow 风格：极简任务图
auto scheduler = co_task::create_scheduler();
auto A = scheduler.emplace([]() { std::cout << "TaskA\n"; });
auto B = scheduler.emplace([]() { std::cout << "TaskB\n"; });
A.precede(B);  // 设置依赖
scheduler.run_and_wait();
```

### 借鉴 oneTBB 的任务组概念
```cpp
// TBB 风格：任务组管理
auto group = scheduler.create_group();
group.run([]() { work1(); });
group.run([]() { work2(); });
group.wait();  // 等待所有任务完成
```

### 借鉴 Folly 的 Future 链式调用
```cpp
// Folly 风格：Future 链式操作
auto result = scheduler.submit([]() { return 42; })
                       .then([](int x) { return x * 2; })
                       .then([](int x) { 
                           std::cout << "Result: " << x << std::endl; 
                       });
result.wait();
```

### 极简单一调度器设计
```cpp
// 核心创新：去掉 task_group，直接使用 task_scheduler
void any_thread_function() {
    auto scheduler = co_task::create_scheduler();  // 直接创建调度器
    
    // 当前线程内直接执行，无跨线程调用
    for (auto& work : get_work_items()) {
        scheduler.run(work);                    // 直接执行，性能接近原生调用
    }
    
    // 开发者控制确认机制
    scheduler.confirm_all();                    // 确认所有任务已正确处理
    
    // 或者精细化控制
    scheduler.run(critical_task);
    if (validate_result()) {
        scheduler.confirm_last();               // 仅确认最后一个任务
    }
}

// 协作开发场景：统一管理多个调度器（带错误处理）
void collaborative_development_example() {
    std::error_code ec;
    
    // 模块A：安全注册调度器
    bool success_a = co_task::register_scheduler(ec, "network_module", co_task::create_scheduler());
    if (!success_a) {
        if (ec == co_task::error_code::scheduler_name_exists) {
            std::cerr << "网络模块调度器已存在！" << std::endl;
        }
    }
    
    // 模块B：安全注册调度器
    bool success_b = co_task::register_scheduler(ec, "database_module", co_task::create_scheduler());
    if (!success_b) {
        std::cerr << "数据库模块注册失败: " << ec.message() << std::endl;
    }
    
    // 模块C：使用其他模块的调度器
    void process_request() {
        auto net_scheduler = co_task::get_scheduler("network_module");
        auto db_scheduler = co_task::get_scheduler("database_module");
        
        net_scheduler.post(fetch_data_task);  // 使用 ASIO post
        db_scheduler.post(save_data_task);
        
        // ASIO 异步执行，无需手动确认
    }
    
    // 程序退出时清理
    co_task::clear_all_schedulers();
}
```

## 质量保证

### 质量检查清单
- [x] 深入分析了现有 libtask 框架的复杂性问题
- [x] 基于实际代码理解提出了轻量句柄设计理念
- [x] 用户故事反映了真实的使用场景和痛点
- [x] 性能要求针对当前线程执行进行了优化量化
- [x] API 设计消除了现有的 4 层抽象复杂性
- [x] 成功标准可衡量且符合用户期望
- [x] 创新的句柄设计解决了跨线程同步问题
- [x] 所有功能需求都基于简化原则设计