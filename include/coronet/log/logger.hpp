// SPDX-License-Identifier: MIT
#pragma once

#include <memory>
#include <string>
#include <string_view>

#include <spdlog/spdlog.h>

namespace coronet::log {

enum class Level { trace, debug, info, warn, error, critical, off };

/// Initialise the global async logger. Idempotent.
/// @param name   logger name (shown in patterns)
/// @param level  initial log level
/// @param file   optional rotating file path; when empty, only stdout is used.
void init(std::string_view name  = "coronet",
          Level            level = Level::info,
          std::string_view file  = {});

/// Retrieve the shared coronet logger (always non-null after init()).
std::shared_ptr<spdlog::logger> get();

void set_level(Level lvl);

}  // namespace coronet::log

// --- Convenience macros ----------------------------------------------
#define CORONET_TRACE(...)    SPDLOG_LOGGER_TRACE(::coronet::log::get(),    __VA_ARGS__)
#define CORONET_DEBUG(...)    SPDLOG_LOGGER_DEBUG(::coronet::log::get(),    __VA_ARGS__)
#define CORONET_INFO(...)     SPDLOG_LOGGER_INFO(::coronet::log::get(),     __VA_ARGS__)
#define CORONET_WARN(...)     SPDLOG_LOGGER_WARN(::coronet::log::get(),     __VA_ARGS__)
#define CORONET_ERROR(...)    SPDLOG_LOGGER_ERROR(::coronet::log::get(),    __VA_ARGS__)
#define CORONET_CRITICAL(...) SPDLOG_LOGGER_CRITICAL(::coronet::log::get(), __VA_ARGS__)
