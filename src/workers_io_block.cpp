#include "workers.hpp"

#include <spdlog/spdlog.h>

#include <sys/select.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <unistd.h>
#include <fcntl.h>

#include <atomic>
#include <thread>
#include <chrono>

/*
    read_worker

    pipeのreadでブロックする典型例。

    SIGTERM後はwrite側からデータを入れて解除する設計。
*/

void workers::read_worker(std::atomic<bool>& stop_flag)
{
    // pipeの作成
    // データフローはwriter → pipefd[1](送信側) → kernel buffer → pipefd[0](受信側) → reader
    int pipefd[2];
    pipe(pipefd);

    spdlog::info("read_worker start");

    // stop_flagを見てpipに1バイト流す装置
    // shutdown coordinator（終了調停役)
    std::thread writer([&]()
    {
        while (!stop_flag.load())
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        // stop解除用データ
        const char c = 'x';
        write(pipefd[1], &c, 1);
    });

    char buf;
    while (!stop_flag.load())
    {
        read(pipefd[0], &buf, 1); // blocking
        spdlog::info("read_worker wakeup");
    }

    writer.join();

    close(pipefd[0]);
    close(pipefd[1]);

    spdlog::info("read_worker stop");
}

/*
    write_worker

    pipeが満杯になるとblockする。

    その状態を作って終了挙動を見る教材。
*/

void workers::write_worker(std::atomic<bool>& stop_flag)
{
    int pipefd[2];
    pipe(pipefd);

    spdlog::info("write_worker start");

    // 非ブロッキング化（重要）
    int flags = fcntl(pipefd[1], F_GETFL, 0);
    fcntl(pipefd[1], F_SETFL, flags | O_NONBLOCK);

    std::thread filler([&]()
    {
        char c = 'a';

        while (!stop_flag.load())
        {
            fd_set write_set;
            FD_ZERO(&write_set);
            FD_SET(pipefd[1], &write_set);

            timeval tv{};
            tv.tv_sec = 0;
            tv.tv_usec = 100 * 1000; // 100ms

            int ret = select(pipefd[1] + 1, nullptr, &write_set, nullptr, &tv);

            if (ret > 0 && FD_ISSET(pipefd[1], &write_set))
            {
                ssize_t n = write(pipefd[1], &c, 1);

                if (n < 0 && errno == EAGAIN)
                {
                    // バッファ満杯でも止まらない
                    continue;
                }
            }
        }
    });

    spdlog::info("write_worker running");

    std::this_thread::sleep_for(std::chrono::seconds(2));

    spdlog::info("stop request");

    stop_flag.store(true);

    filler.join();

    close(pipefd[0]);
    close(pipefd[1]);

    spdlog::info("write_worker stop");
}

/*
    select_worker

    fd監視型ブロッキング
*/

void workers::select_worker(std::atomic<bool>& stop_flag)
{
    int pipefd[2];
    pipe(pipefd);

    spdlog::info("select_worker start");

    while (!stop_flag.load())
    {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(pipefd[0], &set);

        timeval tv{};
        tv.tv_sec = 1;

        int ret = select(pipefd[0] + 1, &set, nullptr, nullptr, &tv);

        if (ret > 0)
        {
            char c;
            read(pipefd[0], &c, 1);
            spdlog::info("select_worker wakeup");
        }
    }

    close(pipefd[0]);
    close(pipefd[1]);

    spdlog::info("select_worker stop");
}

/*
    epoll_worker

    eventfdでwakeする標準構成
*/

void workers::epoll_worker(std::atomic<bool>& stop_flag, int event_fd)
{
    spdlog::info("epoll_worker start");

    int epfd = epoll_create1(0);

    epoll_event ev{};
    ev.events = EPOLLIN;
    ev.data.fd = event_fd;

    epoll_ctl(epfd, EPOLL_CTL_ADD, event_fd, &ev);

    while (!stop_flag.load())
    {
        epoll_event events[1];
        int n = epoll_wait(epfd, events, 1, -1);

        if (n > 0)
        {
            uint64_t v;
            read(event_fd, &v, sizeof(v));
            spdlog::info("epoll_worker wakeup");
        }
    }

    close(epfd);

    spdlog::info("epoll_worker stop");
}
