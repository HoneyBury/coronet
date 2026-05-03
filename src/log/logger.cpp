// SPDX-License-Identifier: MIT
#include "coronet/log/logger.hpp"

#include <memory>
#include <mutex>
#include <vector>

#include <spdlog/async.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>

namespace coronet::log {

namespace {

std::once_flag                 g_once;
std::shared_ptr<spdlog::logger> g_logger;

spdlog::level::level_enum to_spd(Level lvl) {
    using L = Level;
    switch (lvl) {
        case L::trace:    return spdlog::level::trace;
        case L::debug:    return spdlog::level::debug;
        case L::info:     return spdlog::level::info;
        case L::warn:     return spdlog::level::warn;
        case L::error:    return spdlog::level::err;
        case L::critical: return spdlog::level::critical;
        case L::off:      return spdlog::level::off;
    }
    return spdlog::level::info;
}

}  // namespace

void init(std::string_view name, Level level, std::string_view file) {
    std::call_once(g_once, [&] {
        spdlog::init_thread_pool(8192, 1);

        std::vector<spdlog::sink_ptr> sinks;
        sinks.push_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());
        if (!file.empty()) {
            constexpr std::size_t kMax = 50 * 1024 * 1024;  // 50 MiB
            sinks.push_back(std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
                std::string(file), kMax, 5));
        }

        g_logger = std::make_shared<spdlog::async_logger>(
            std::string(name),
            sinks.begin(), sinks.end(),
            spdlog::thread_pool(),
            spdlog::async_overflow_policy::block);

        g_logger->set_level(to_spd(level));
        g_logger->set_pattern("[%Y-%m-%d %H:%M:%S.%f] [%n] [%^%l%$] [t:%t] %v");
        spdlog::register_logger(g_logger);
    });
}

std::shared_ptr<spdlog::logger> get() {
    if (!g_logger) {
        init();  // safe bootstrap for users who skipped explicit init
    }
    return g_logger;
}

void set_level(Level lvl) { get()->set_level(to_spd(lvl)); }

}  // namespace coronet::log
