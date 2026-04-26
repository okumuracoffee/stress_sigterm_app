#include "signal_manager.hpp"

#include <condition_variable>
#include <csignal>

#include <pthread.h>
#include <spdlog/spdlog.h>
#include <sys/eventfd.h>

extern std::condition_variable g_cv;

/*
    block_sigterm()

    全スレッドで SIGTERM を block する。

    この状態で新規生成された thread も
    signal mask を継承する。

    つまり worker が勝手に SIGTERM を受信しない。

    これをしないと、
    どの thread が signal を受けるか読みにくくなる。
*/

void signal_manager::block_sigterm()
{
    sigset_t set;

    sigemptyset(&set);
    sigaddset(&set, SIGTERM);

    pthread_sigmask(SIG_BLOCK, &set, nullptr);
}

/*
    sigwait() 採用理由

    signal handler より安全。

    handler 内では通常、
    malloc / mutex / logger 等が危険。

    sigwait は通常スレッド文脈なので、
    ログ出力や通知処理を書きやすい。
*/

void signal_manager::wait_sigterm(
    std::atomic<bool>& stop_flag,
    int event_fd)
{
    sigset_t set;

    sigemptyset(&set);
    sigaddset(&set, SIGTERM);

    int sig = 0;

    spdlog::info("signal thread waiting SIGTERM");

    sigwait(&set, &sig);

    spdlog::info("SIGTERM received");

    /*
        全workerへ停止通知
    */
    stop_flag.store(true);

    /*
        poll() ブロック解除

        I/O worker が永遠に待たないよう起こす。
    */
    eventfd_write(event_fd, 1);

    /*
        condition_variable 待機解除
    */
    g_cv.notify_all();
}
