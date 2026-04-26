#include "accept_worker.hpp"
#include <atomic>
#include <thread>
#include <vector>

#include <spdlog/spdlog.h>

#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>

namespace workers
{

void accept_worker(std::atomic<bool>& stop_flag, int server_fd, int shutdown_fd)
{
    spdlog::info("accept_worker start");

    int epfd = epoll_create1(0);

    epoll_event ev_server{};
    ev_server.events = EPOLLIN;
    ev_server.data.fd = server_fd;

    epoll_event ev_shutdown{};
    ev_shutdown.events = EPOLLIN;
    ev_shutdown.data.fd = shutdown_fd;

    epoll_ctl(epfd, EPOLL_CTL_ADD, server_fd, &ev_server);
    epoll_ctl(epfd, EPOLL_CTL_ADD, shutdown_fd, &ev_shutdown);

    while (!stop_flag.load())
    {
        epoll_event events[2];

        int n = epoll_wait(epfd, events, 2, -1);

        for (int i = 0; i < n; i++)
        {
            int fd = events[i].data.fd;

            if (fd == shutdown_fd)
            {
                uint64_t v;
                read(shutdown_fd, &v, sizeof(v));

                spdlog::info("accept_worker shutdown event");
                goto exit_loop;
            }

            if (fd == server_fd)
            {
                sockaddr_in client_addr{};
                socklen_t len = sizeof(client_addr);

                int client_fd = accept(server_fd, (sockaddr*)&client_addr, &len);

                if (client_fd >= 0)
                {
                    spdlog::info("client accepted fd={}", client_fd);

                    // 必要ならここで epoll に追加 or workerへ渡す
                }
            }
        }
    }

exit_loop:

    close(epfd);

    spdlog::info("accept_worker stop");
}

} // namespace workers
