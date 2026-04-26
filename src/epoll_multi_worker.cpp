#include "epoll_multi_worker.hpp"

#include <spdlog/spdlog.h>

#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <unistd.h>
#include <fcntl.h>

#include <thread>
#include <chrono>

/*
    epoll_multi_worker

    目的：
    ・複数I/Oをepollで監視
    ・SIGTERMで安全に終了
*/
void workers::epoll_multi_worker(std::atomic<bool>& stop_flag, int event_fd)
{
    spdlog::info("epoll_multi_worker start");

    /*
        shutdown_fd をローカル生成するのはNG
        → event_fd に統一する
    */

    int pipe1[2];
    int pipe2[2];

    pipe(pipe1);
    pipe(pipe2);

    int epfd = epoll_create1(0);

    epoll_event ev1{};
    ev1.events = EPOLLIN;
    ev1.data.fd = pipe1[0];

    epoll_event ev2{};
    ev2.events = EPOLLIN;
    ev2.data.fd = pipe2[0];

    epoll_event ev3{};
    ev3.events = EPOLLIN;
    ev3.data.fd = event_fd;   // ★ここが重要

    epoll_ctl(epfd, EPOLL_CTL_ADD, pipe1[0], &ev1);
    epoll_ctl(epfd, EPOLL_CTL_ADD, pipe2[0], &ev2);
    epoll_ctl(epfd, EPOLL_CTL_ADD, event_fd, &ev3);

    std::thread producer([&]()
    {
        char a = 'A';
        char b = 'B';

        while (!stop_flag.load())
        {
            write(pipe1[1], &a, 1);
            write(pipe2[1], &b, 1);
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
    });

    while (!stop_flag.load())
    {
        epoll_event events[3];

        int n = epoll_wait(epfd, events, 3, 100);

        for (int i = 0; i < n; i++)
        {
            int fd = events[i].data.fd;

            if (fd == pipe1[0])
            {
                char c;
                read(fd, &c, 1);
                spdlog::info("epoll_multi_worker pipe1 event");
            }
            else if (fd == pipe2[0])
            {
                char c;
                read(fd, &c, 1);
                spdlog::info("epoll_multi_worker pipe2 event");
            }
            else if (fd == event_fd)
            {
                uint64_t v;
                read(fd, &v, sizeof(v));

                spdlog::info("epoll_multi_worker shutdown event");

                stop_flag.store(true);
            }
        }
    }
    spdlog::info("producer.join() pre");
    producer.join();
    spdlog::info("producer.join() post");
    close(pipe1[0]);
    close(pipe1[1]);
    close(pipe2[0]);
    close(pipe2[1]);

    close(epfd);

    spdlog::info("epoll_multi_worker stop");
}
