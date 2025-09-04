#pragma once

#include <string>
#include <string_view>
#include <memory_resource>
#include <system_error>

#include "task_group.hpp"
#include "error_code.hpp"

namespace task {

class task_scheduler
{
private:
    std::pmr::unordered_map<std::string, std::shared_ptr<task_group>> tg_map_;
    
public:
    task_scheduler()= default;
    ~task_scheduler() = default;

    task_scheduler(const task_scheduler &) = delete;
    task_scheduler &operator=(const task_scheduler &) = delete;

    task_scheduler(task_scheduler &&) = delete;
    task_scheduler &operator=(task_scheduler &&) = delete;

public:
    /**
     * @brief 创建一个任务调度起组
     *      约定： 一个模块只允许一个任务调度组
     *      如果已经存在，返回false
     * @param name      任务调度组名称
     * @param tg        任务调度组对象[传出值]
     * @return true     成功
     * @return false    失败
     */
    bool create_tg(std::string_view name, std::shared_ptr<task_group> &tg)
    {
        std::string k(name.data(),name.size());
        auto iter = tg_map_.find(k);
        if (iter != tg_map_.end()) {
            return false;
        }

        tg = std::make_shared<task_group>();
        tg_map_.insert(std::make_pair(name.data(), tg));

        return true;
    }

    /**
     * @brief 查找一个任务调度组
     *        如果不存在，返回false
     * @param name      任务调度组名称
     * @param tg        任务调度组对象[传出值]
     * @return true     成功
     * @return false    失败
     */
    bool find_tg(std::string_view name, std::shared_ptr<task_group> &tg)
    {
        std::string k(name.data(),name.size());

        auto iter = tg_map_.find(k);
        if (iter == tg_map_.end()) {
            return false;
        }

        tg = iter->second;
        return true;
    }

    /**
     * @brief 注册一个任务调度组
     *
     * @param name      任务调度组名称
     * @param tg        任务调度组对象[传入值]
     * @return true     成功
     * @return false    失败
     */
    bool register_tg(std::error_code &ec, std::string_view name, std::shared_ptr<task_group> &tg)
    {
        std::string k(name.data(), name.size());
        auto iter = tg_map_.find(k);
        if (iter != tg_map_.end()) {
            task::error_code::set(ec, task::error_type::LIBTASK_TASK_GROUP_ALREADY_REGISTERED);
            return false;
        }

        tg_map_[k] = tg;
        return true;
    }
};

} // namespace task
