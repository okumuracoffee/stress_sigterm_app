cmake_minimum_required(VERSION 3.10)

project(stress_sigterm_app)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(spdlog REQUIRED)

include_directories(include)

add_executable(app
    src/main.cpp
    src/app.cpp
    src/logger.cpp
    src/signal_manager.cpp
    src/workers.cpp
    src/workers_io_block.cpp
    src/workers_sync_block.cpp
    src/epoll_multi_worker.cpp
    src/accept_worker.cpp
)

target_link_libraries(app
    PRIVATE
        pthread
        spdlog::spdlog
)
