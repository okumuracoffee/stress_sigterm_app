#include "workers.hpp"

#include <spdlog/spdlog.h>

#include <atomic>
#include <thread>
#include <chrono>

#include <sys/syscall.h>
#include <linux/futex.h>
#include <unistd.h>

/*
    sleep_worker

    sleepはSIGTERMだけでは起きないため分割sleepで制御
*/

void workers::sleep_worker(std::atomic<bool>& stop_flag)
{
    spdlog::info("sleep_worker start");

    while (!stop_flag.load())
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        spdlog::info("sleep_worker tick");
    }

    spdlog::info("sleep_worker stop");
}

/*
    futex_worker

    Linux低レベル同期原語

    stop_flagを監視しつつ futex WAIT を模擬
*/

void workers::futex_worker(std::atomic<bool>& stop_flag,
                  std::atomic<int>& futex_var)
{
    spdlog::info("futex_worker start");

    while (!stop_flag.load())
    {
        // futex_var が 0 のままなら、カーネルでスリープする
        syscall(SYS_futex, &futex_var,
                FUTEX_WAIT, 0, nullptr, nullptr, 0);
    }

    syscall(SYS_futex, &futex_var, FUTEX_WAKE, 1);

    spdlog::info("futex_worker stop");
}
