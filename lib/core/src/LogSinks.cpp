//
// Sink implementations using C++23 features and platform debug output.
//
#include <SGL/LogSinks.hpp>

#include <format>
#include <iostream>
#include <utility>

#if defined(_WIN32)
#  ifndef _WIN32_WINNT
#    define _WIN32_WINNT 0x0A00
#  endif
#  include <windows.h>
#  ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#    define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#  endif
#elif defined(__APPLE__)
#  include <os/log.h>
#endif

#if __has_include(<print>)
#  include <print>
#  define SGL_HAS_PRINT 1
#else
#  define SGL_HAS_PRINT 0
#endif

namespace
{
    constexpr std::string_view kResetColor = "\033[0m";

    [[nodiscard]] constexpr std::string_view LevelColor(SGL::LogLevel level) noexcept
    {
        switch (level)
        {
            case SGL::LogLevel::Trace:    return "\033[90m";   // gray
            case SGL::LogLevel::Debug:    return "\033[36m";   // cyan
            case SGL::LogLevel::Info:     return "\033[32m";   // green
            case SGL::LogLevel::Warning:  return "\033[33m";   // yellow
            case SGL::LogLevel::Error:    return "\033[31m";   // red
            case SGL::LogLevel::Critical: return "\033[1;91m"; // bright red, bold
            case SGL::LogLevel::Off:
            default:                      return "";
        }
    }

    void EnableWindowsVirtualTerminal()
    {
#if defined(_WIN32)
        // Enable ANSI escape processing once for the standard output stream.
        static const bool enabled = []() noexcept -> bool
        {
            const HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
            if (handle == INVALID_HANDLE_VALUE || handle == nullptr)
            {
                return false;
            }
            DWORD mode = 0;
            if (!GetConsoleMode(handle, &mode))
            {
                return false;
            }
            return SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
        }();
        (void)enabled;
#endif
    }
}

namespace SGL
{
    void ConsoleSink::write(LogLevel level, std::string_view message)
    {
        EnableWindowsVirtualTerminal();
        const std::string_view color = LevelColor(level);
#if SGL_HAS_PRINT
        std::println("{}{}{}", color, message, kResetColor);
#else
        std::cout << std::vformat("{}{}{}\n", std::make_format_args(color, message, kResetColor)) << std::flush;
#endif
    }

    void FileSink::write(LogLevel, std::string_view message)
    {
        if (!m_stream.is_open())
        {
            m_stream.open(m_path, std::ios::out | std::ios::app);
        }
        if (m_stream.is_open())
        {
            m_stream << std::vformat("{}\\n", std::make_format_args(message)) << std::flush;
        }
    }

    void PlatformDebugSink::write(LogLevel level, std::string_view message)
    {
        (void)level;
        const std::string line{message};
#if defined(_WIN32)
        OutputDebugStringA(line.c_str());
        OutputDebugStringA("\n");
#elif defined(__APPLE__)
        os_log(OS_LOG_DEFAULT, "%{public}s", line.c_str());
#else
        std::cerr << line << '\n';
#endif
    }
}
