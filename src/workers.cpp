#include "workers.hpp"

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <poll.h>
#include <thread>

#include <spdlog/spdlog.h>
#include <sys/eventfd.h>
#include <unistd.h>

std::mutex g_mutex;
std::condition_variable g_cv;

/*
    cpu_worker

    CPU負荷模擬。

    busy loop 中でも stop_flag を見るため、
    停止不能にはならない。
*/

void workers::cpu_worker(std::atomic<bool>& stop_flag)
{
    spdlog::info("cpu_worker start");

    volatile std::uint64_t x = 0;

    while (!stop_flag.load())
    {
        ++x;

        if (x % 100000000 == 0)
        {
            spdlog::info("cpu_worker heartbeat");
        }
    }

    spdlog::info("cpu_worker stop");
}

/*
    io_worker

    poll(-1) は無期限待機。

    stop_flag だけでは起きない。
    eventfd_write が必要。

    ここがブロッキングI/O設計の核心。

    危険例:

    stop_flag=true だけ設定
      ↓
    pollが起きない
      ↓
    join永久待ち
*/

void workers::io_worker(
    std::atomic<bool>& stop_flag,
    int event_fd)
{
    spdlog::info("io_worker start");

    pollfd pfd {};
    pfd.fd = event_fd;
    pfd.events = POLLIN;

    while (true)
    {
        int ret = poll(&pfd, 1, 100);

        if (ret > 0)
        {
            std::uint64_t value = 0;
            read(event_fd, &value, sizeof(value));

            spdlog::info("io_worker wakeup");
            break;
        }
    }

    spdlog::info("io_worker stop");
}

/*
    cv_worker

    condition_variable 待機模擬。

    notify_all() で解除する。
*/

void workers::cv_worker(std::atomic<bool>& stop_flag)
{
    spdlog::info("cv_worker start");

    std::unique_lock<std::mutex> lock(g_mutex);

    while (!stop_flag.load())
    {
        g_cv.wait(lock);

        spdlog::info("cv_worker wakeup");
    }

    spdlog::info("cv_worker stop");
}

/*
    log_spam_worker

    最悪条件テスト用。

    常時ログ出力しキュー圧迫を再現。

    これでも shutdown できるかを見る。

    実運用でこれに近いのは、

    - エラー連打
    - リトライ連打
    - デバッグログ出しすぎ

    など。
*/

void workers::log_spam_worker(std::atomic<bool>& stop_flag)
{
    spdlog::info("log_spam_worker start");

    std::uint64_t count = 0;

    while (!stop_flag.load())
    {
        //spdlog::info("SPAM LOG {}", count++);
    }

    spdlog::info("log_spam_worker stop");
}
