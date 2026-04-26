#include "app.hpp"

#include <atomic>
#include <thread>
#include <vector>

#include <spdlog/spdlog.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <sys/syscall.h>
#include <linux/futex.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstring>
#include <cstdint>
#include <cerrno>

#include "logger.hpp"
#include "signal_manager.hpp"
#include "workers.hpp"
#include "epoll_multi_worker.hpp"
#include "accept_worker.hpp"

/*
    run() が本体。

    安全性の核は終了順序。

    stop通知
      ↓
    signal thread join
      ↓
    worker join
      ↓
    fd close
      ↓
    logger shutdown

    この順が重要。
*/

struct NamedThread
{
    const char* name;
    std::thread th;
};

int App::run()
{


    /*
        signal mask は thread生成前に設定。

        後からだと既存workerへ反映漏れがあり得る。
    */
    signal_manager::block_sigterm();
    // spdlogの内部スレッドがSIGTERMブロック状態にするために
    // block_sigtermよりあとにlogger::init();すること。
    logger::init();

    std::atomic<bool> stop_flag{false};
    std::atomic<int> futex_var{0};
    int event_fd = eventfd(0, 0);

    if (event_fd < 0)
    {
        spdlog::error("eventfd create failed");
        return 1;
    }

    int server_fd = create_server_fd(8080);

    if (server_fd < 0)
    {
        return 1;
    }

    std::vector<NamedThread> worker_threads;

    worker_threads.push_back({
        "cpu_worker",
        std::thread(workers::cpu_worker, std::ref(stop_flag))
    });

    worker_threads.push_back({
        "io_worker",
        std::thread(workers::io_worker, std::ref(stop_flag), event_fd)
    });

    worker_threads.push_back({
        "cv_worker",
        std::thread(workers::cv_worker, std::ref(stop_flag))
    });

    worker_threads.push_back({
        "log_spam_worker",
        std::thread(workers::log_spam_worker, std::ref(stop_flag))
    });

    worker_threads.push_back({
        "read_worker",
        std::thread(workers::read_worker, std::ref(stop_flag))
    });

    worker_threads.push_back({
        "write_worker",
        std::thread(workers::write_worker, std::ref(stop_flag))
    });

    worker_threads.push_back({
        "select_worker",
        std::thread(workers::select_worker, std::ref(stop_flag))
    });

    worker_threads.push_back({
        "epoll_worker",
        std::thread(workers::epoll_worker, std::ref(stop_flag), event_fd)
    });

    worker_threads.push_back({
        "sleep_worker",
        std::thread(workers::sleep_worker, std::ref(stop_flag))
    });

    worker_threads.push_back({
        "futex_worker",
        std::thread(workers::futex_worker, std::ref(stop_flag), std::ref(futex_var))
    });

    worker_threads.push_back({
        "epoll_multi_worker",
        std::thread(workers::epoll_multi_worker, std::ref(stop_flag), event_fd)
    });

    // worker_threads.push_back({
    //     "accept_worker",
    //     std::thread(workers::accept_worker, std::ref(stop_flag), server_fd, event_fd)
    // });

    /*
        SIGTERM専用 thread
    */
    std::thread signal_thread(
        signal_manager::wait_sigterm,
        std::ref(stop_flag),
        event_fd);

    spdlog::info("all threads started");

    /*
        SIGTERM到来待ち
    */
    signal_thread.join();

    spdlog::info("signal thread joined");

    /*
        念のため再度 wakeup。
        race回避の保険として有効。
    */
    eventfd_write(event_fd, 1);

    futex_var.store(1);
    syscall(SYS_futex, &futex_var, FUTEX_WAKE, 1);

    /*
        全worker回収

        joinせず main終了は危険。
        生存threadを置き去りにしやすい。
    */
    for (auto& w : worker_threads)
    {
        if (w.th.joinable())
        {
            spdlog::info("ABOUT TO JOIN: {}", w.name);

            w.th.join();

            spdlog::info("JOIN DONE: {}", w.name);
        }
    }

    spdlog::info("all workers joined");

    close(event_fd);

    /*
        最後に logger 終了
    */
    logger::shutdown();

    return 0;
}

int App::create_server_fd(uint16_t port)
{
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0)
    {
        spdlog::error("socket create failed");
        return -1;
    }

    // 再利用可能にする（開発ではほぼ必須）
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(server_fd, (sockaddr*)&addr, sizeof(addr)) < 0)
    {
        spdlog::error("bind failed: {}", strerror(errno));
        close(server_fd);
        return -1;
    }

    if (listen(server_fd, 128) < 0)
    {
        spdlog::error("listen failed: {}", strerror(errno));
        close(server_fd);
        return -1;
    }

    spdlog::info("server listening on port {}", port);

    return server_fd;
}
