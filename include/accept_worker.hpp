#pragma once

#include <atomic>

namespace workers
{
    void accept_worker(std::atomic<bool>& stop_flag, int server_fd, int shutdown_fd);
}
