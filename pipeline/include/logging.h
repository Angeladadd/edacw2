#pragma once
#ifndef LOGGING_H
#define LOGGING_H

#include <chrono>
#include <cstdio>
#include <string_view>
#include <fmt/core.h>
#include <fmt/chrono.h>

namespace logger {

  enum class Level { Info, Warn, Error };

  inline void log_impl(Level lvl,
                       const char* file,
                       int         line,
                       std::string_view msg)
  {
      const char* lvl_str =
        (lvl == Level::Info ?  "INFO"  :
         lvl == Level::Warn ?  "WARN"  : "ERROR");
      auto& out = (lvl == Level::Error ? stderr : stdout);

      auto now = std::chrono::system_clock::now();
      fmt::print(out,
        "[{:%Y-%m-%d %H:%M:%S}] [{}] {}:{} {}\n",
        now, lvl_str, file, line, msg);
  }

} // namespace logger

// Convenience macros
#define LOG_I(...)  logger::log_impl(logger::Level::Info,  __FILE__, __LINE__, fmt::format(__VA_ARGS__))
#define LOG_W(...)  logger::log_impl(logger::Level::Warn,  __FILE__, __LINE__, fmt::format(__VA_ARGS__))
#define LOG_E(...)  logger::log_impl(logger::Level::Error, __FILE__, __LINE__, fmt::format(__VA_ARGS__))

#endif // LOGGING_H