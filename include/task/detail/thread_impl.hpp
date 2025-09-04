#pragma once

#if defined(__linux__)
#include <pthread.h>
#endif


namespace task::detail {

inline void set_thread_name(const char *name)
{
#if defined(__linux__)
    pthread_setname_np(pthread_self(), name);
#endif
}

} // namespace task::detail

