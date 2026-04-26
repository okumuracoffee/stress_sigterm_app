#pragma once

#include <atomic>

/*
    workers

    ワーカーは停止可能であることが絶対条件。

    while(true) のような停止不能設計は危険。

    必ず stop_flag を監視し、
    外部から終了指示できる構造にする。
*/

namespace workers
{
    void cpu_worker(std::atomic<bool>& stop_flag);

    void io_worker(
        std::atomic<bool>& stop_flag,
        int event_fd);

    void cv_worker(std::atomic<bool>& stop_flag);

    void log_spam_worker(std::atomic<bool>& stop_flag);

    // ===== IO blocking workers =====
    void read_worker(std::atomic<bool>& stop_flag);
    void write_worker(std::atomic<bool>& stop_flag);
    void select_worker(std::atomic<bool>& stop_flag);
    void epoll_worker(std::atomic<bool>& stop_flag, int event_fd);

    // ===== sync blocking workers =====
    void sleep_worker(std::atomic<bool>& stop_flag);
    void futex_worker(std::atomic<bool>& stop_flag, std::atomic<int>& futex_var);
}
