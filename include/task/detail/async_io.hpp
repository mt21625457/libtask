#pragma once

#include "config.hpp"

#if defined(__LIBTASK_USE_STANDALONE_ASIO__)

#include <asio.hpp>

namespace task {
namespace async_io = asio;
}

#elif defined(__LIBTASK_USE_BOOST_ASIO__)

#include <boost/asio.hpp>   

namespace task {
namespace async_io = boost::asio;
}

#else

#endif

namespace task {

template <typename T>
using awaitable_t = async_io::awaitable<T>;

using io_ctx_t = async_io::io_context;

} // namespace task
