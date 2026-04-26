#include "logger.hpp"

#include <memory>

#include <spdlog/async.h>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>

namespace logger
{
    void init()
    {
        constexpr std::size_t queue_size = 8192;
        constexpr std::size_t thread_count = 1;

        spdlog::init_thread_pool(queue_size, thread_count);

        auto sink =
            std::make_shared<spdlog::sinks::stdout_color_sink_mt>();

        auto async_logger =
            std::make_shared<spdlog::async_logger>(
                "main_logger",
                sink,
                spdlog::thread_pool(),
                spdlog::async_overflow_policy::block);

        spdlog::set_default_logger(async_logger);

        spdlog::set_pattern("[%H:%M:%S.%e] [%t] [%l] %v");

        spdlog::info("logger initialized");
    }

    void shutdown()
    {
        spdlog::info("logger shutdown start");
        spdlog::shutdown();
    }
}

