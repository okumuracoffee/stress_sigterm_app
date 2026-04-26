#pragma once

#include <atomic>

namespace workers
{
    void epoll_multi_worker(std::atomic<bool>& stop_flag,  int event_fd);
}
