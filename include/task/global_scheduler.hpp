#pragma once

#include "task/task_group.hpp"

#include <memory>
#include <string_view>
#include <system_error>

#include <task/task.hpp>

/**
 * @brief 全局调度器
 *
 */

namespace task {

class global_scheduler
{
private:
    std::unique_ptr<task::task_scheduler> scheduler_;

public:
    global_scheduler() : scheduler_(std::make_unique<task::task_scheduler>()){};
    ~global_scheduler() = default;

    global_scheduler(const global_scheduler &) = delete;
    global_scheduler &operator=(const global_scheduler &) = delete;

    global_scheduler(global_scheduler &&) = delete;
    global_scheduler &operator=(global_scheduler &&) = delete;

public:
    static global_scheduler &pins()
    {
        static global_scheduler gs;
        return gs;
    }

public:
    bool init(std::error_code &ec) { return true; }

    bool register_task_group(std::error_code &ec, std::string_view name,
                             std::shared_ptr<task::task_group> task_group)
    {
        bool rc = scheduler_->register_tg(ec, name, task_group);
        if (!rc) {
            return false;
        }
        return true;
    }

    void run() {}

protected:
};

} // namespace task
