#pragma once

#include "async_executor.hpp"

#include "async_executor_group.hpp"

namespace task {

using task_group = async_executor_group<async_executor,async_executors>;

}


