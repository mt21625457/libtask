/**
 * @file error_code.hpp
 * @author yangjianbo (yangjianbo@leagsoft.com)
 * @brief
 * @version 0.1
 * @date 2023-10-08
 *
 * @copyright Copyright (c) 2023
 *
 */

#pragma once

#include <string>
#include <system_error>

namespace task {

enum class error_type
{
    LIBTASK_ASYNC_EXECUTOR_START_FAILED = 10000,   // 异步执行器启动失败
    LIBTASK_TASK_GROUP_ALREADY_REGISTERED = 10001, // task group 已经注册
};

class error_code : public std::error_category
{

public:
    error_code(/* args */) = default;
    ~error_code() = default;

    static error_code &pins()
    {
        static error_code ec;
        return ec;
    }

public:
    static void set(std::error_code &ec, error_type type)
    {
        int ev = static_cast<int>(type);
        ec.assign(ev, error_code::pins());
    }

public:
    const char *name() const noexcept override { return name_.c_str(); }

    std::string message(int ev) const override
    {
        error_type type = static_cast<error_type>(ev);
        switch (type) {
        case error_type::LIBTASK_ASYNC_EXECUTOR_START_FAILED:
            return std::string("libtask async executor start failed");

        case error_type::LIBTASK_TASK_GROUP_ALREADY_REGISTERED:
            return std::string("libtask task group already registered");

        default:
            break;
        }

        return std::string("libtask unknown error");
    }

private:
    std::string name_{"libtask.error_code"};
};

} // namespace task