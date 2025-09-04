#pragma once

#include "detail/async_io.hpp"

#include "detail/executor.hpp"
#include "detail/executors.hpp"

#include "detail/task_context.hpp"
#include "detail/task_contexts.hpp"

namespace task {


using async_executor = detail::executor<detail::task_context>;

using async_executors = detail::executors<detail::task_contexts>;



} // namespace task

