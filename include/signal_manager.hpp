#pragma once

#include <atomic>

/*
    signal_manager

    Linux signal はプロセスへ配送される概念であり、
    スレッド単位制御には明示的設計が必要。

    本コードでは、

    全スレッドで SIGTERM block
        ↓
    専用スレッドだけ sigwait()

    により安全制御する。
*/

namespace signal_manager
{
    void block_sigterm();

    void wait_sigterm(
        std::atomic<bool>& stop_flag,
        int event_fd);
}
