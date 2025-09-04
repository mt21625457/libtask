#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

namespace task {

template <typename Ex, typename Exs>
class async_executor_group
{
private:
    struct data
    {
        std::unordered_map<std::string, std::shared_ptr<Ex>> exgroup;
        std::unordered_map<std::string, std::shared_ptr<Exs>> exsgroup;
    };

    std::unique_ptr<data> data_;

public:
    async_executor_group() : data_(std::make_unique<data>()){};
    ~async_executor_group() = default;

public:
    /**
     * @brief   创建异步执行器
     *          如果已经存在，返回false
     * @param name      执行器名称
     * @param ex        执行器对象[传出值]
     * @return true     成功
     * @return false    失败
     */
    bool create_ex(std::string_view name, std::shared_ptr<Ex> &ex)
    {
        auto it = data_->exgroup.find(name.data());
        if (it != data_->exgroup.end()) {
            return false;
        }

        auto executor = std::make_shared<Ex>();
        data_->exgroup.emplace(name, executor);
        ex = executor;
        return true;
    }

    /**
     * @brief   创建 pool异步执行器
     *          如果已经存在，返回false
     * @param name      执行器名称
     * @param exs        执行器对象[传出值]
     * @return true     成功
     * @return false    失败
     */
    bool create_exs(std::string_view name, std::shared_ptr<Exs> &exs)
    {
        auto it = data_->exsgroup.find(name.data());
        if (it != data_->exsgroup.end()) {
            return false;
        }

        auto executor = std::make_shared<Exs>();
        data_->exsgroup.emplace(name, exs);
        exs = executor;
        return true;
    }

    /**
     * @brief   查找异步执行器
     *          如果已经存在，返回false
     * @param name      执行器名称
     * @param ex        执行器对象[传出值]
     * @return true     成功
     * @return false    失败
     */
    bool find_ex(std::string_view name, std::shared_ptr<Ex> &ex)
    {
        auto it = data_->exgroup.find(name.data());
        if (it == data_->exgroup.end()) {
            return false;
        }

        ex = it->second;
        return true;
    }

    /**
     * @brief   查找异步执行器
     *          如果已经存在，返回false
     * @param name      执行器名称
     * @param exs       执行器对象[传出值]
     * @return true     成功
     * @return false    失败
     */
    bool find_exs(std::string_view name, std::shared_ptr<Exs> &exs)
    {
        auto it = data_->exsgroup.find(name.data());
        if (it == data_->exsgroup.end()) {
            return false;
        }

        exs = it->second;
        return true;
    }

    /**
     * @brief  注册自定义的 异步执行器pool
     *
     * @param name      执行器名称
     * @param ex        执行器对象[传入值]
     * @return true     成功
     * @return false    失败
     */
    bool register_ex(std::string_view name, std::shared_ptr<Ex> &ex)
    {
        std::string k(name.data(), name.size());

        auto it = data_->exgroup.find(k);
        if (it != data_->exgroup.end()) {
            return false;
        }

        data_->exgroup[k] = ex;
        return true;
    }

    /**
     * @brief  注册自定义的 异步执行器
     *
     * @param name      执行器名称
     * @param ex        执行器对象[传入值]
     * @return true     成功
     * @return false    失败
     */
    bool register_exs(std::string_view name, std::shared_ptr<Exs> &exs)
    {
        std::string k(name.data(), name.size());

        auto it = data_->exsgroup.find(k);
        if (it != data_->exsgroup.end()) {
            return false;
        }

        data_->exsgroup[k] = exs;
        return true;
    }
};


} // namespace task
