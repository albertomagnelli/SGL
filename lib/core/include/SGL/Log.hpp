//
// Logging system using C++23 features: std::format, source_location, concepts, and stream style.
//
#pragma once

#include <SGL/Types.hpp>

#include <format>
#include <functional>
#include <memory>
#include <mutex>
#include <sstream>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifndef SGL_LOG_MIN_LEVEL
#  ifdef NDEBUG
#    define SGL_LOG_MIN_LEVEL 2   // Info in release builds
#  else
#    define SGL_LOG_MIN_LEVEL 0   // Trace in debug builds
#  endif
#endif

namespace SGL
{
    enum class LogLevel : u8
    {
        Trace = 0,
        Debug = 1,
        Info = 2,
        Warning = 3,
        Error = 4,
        Critical = 5,
        Off = 6
    };

    [[nodiscard]] constexpr std::string_view levelName(LogLevel level) noexcept
    {
        switch (level)
        {
            case LogLevel::Trace: return "TRACE";
            case LogLevel::Debug: return "DEBUG";
            case LogLevel::Info: return "INFO";
            case LogLevel::Warning: return "WARN";
            case LogLevel::Error: return "ERROR";
            case LogLevel::Critical: return "FATAL";
            case LogLevel::Off: return "OFF";
        }
        return "?";
    }

    class ILogSink
    {
    public:
        virtual ~ILogSink() = default;
        virtual void write(LogLevel level, std::string_view message) = 0;
    };

    // A sink only needs to provide write(LogLevel, string_view) - inheritance is not required.
    template <typename T>
    concept LogSink = requires(T& sink, LogLevel level, std::string_view message)
    {
        sink.write(level, message);
    };

    class CallbackSink final : public ILogSink
    {
    public:
        using Callback = std::function<void(LogLevel, std::string_view)>;

        explicit CallbackSink(Callback callback) : m_callback(std::move(callback)) {}

        void write(LogLevel level, std::string_view message) override
        {
            m_callback(level, message);
        }

    private:
        Callback m_callback;
    };

    class LogStream;

    class Logger
    {
    public:
        static Logger& instance();

        Logger();
        Logger(const Logger&) = delete;
        Logger& operator=(const Logger&) = delete;
        Logger(Logger&&) = delete;
        Logger& operator=(Logger&&) = delete;

        void setLevel(LogLevel level) noexcept { m_level = level; }
        [[nodiscard]] LogLevel level() const noexcept { return m_level; }

        void addSink(std::unique_ptr<ILogSink> sink);
        void clearSinks() noexcept;

        // A parameter pack must not be followed by a default argument:
        // log() takes the call site from the function, logAt() from the macro or caller.
        template <typename... Args>
        void log(LogLevel level, std::format_string<Args...> format, Args&&... args)
        {
            logAt(level, std::source_location::current(), format, std::forward<Args>(args)...);
        }

        template <typename... Args>
        void logAt(LogLevel level, std::source_location location,
                   std::format_string<Args...> format, Args&&... args)
        {
            if (level == LogLevel::Off || static_cast<u8>(level) < static_cast<u8>(m_level))
            {
                return;
            }
            write(level, std::vformat(format.get(), std::make_format_args(args...)), location);
        }

        [[nodiscard]] LogStream stream(LogLevel level,
                                       std::source_location location = std::source_location::current());

        // Applies the prefix, filter, and sink output; used by log() and LogStream.
        void write(LogLevel level, std::string_view message, const std::source_location& location);

    private:
        LogLevel m_level;
        std::vector<std::unique_ptr<ILogSink>> m_sinks;
        std::mutex m_mutex;
    };

    class LogStream
    {
    public:
        LogStream(Logger& logger, LogLevel level, std::source_location location)
            : m_logger(logger), m_level(level), m_location(location) {}

        ~LogStream()
        {
            m_logger.write(m_level, m_stream.str(), m_location);
        }

        LogStream(const LogStream&) = delete;
        LogStream& operator=(const LogStream&) = delete;
        LogStream(LogStream&&) = delete;
        LogStream& operator=(LogStream&&) = delete;

        template <typename T>
        LogStream& operator<<(const T& value)
        {
            m_stream << value;
            return *this;
        }

    private:
        Logger& m_logger;
        LogLevel m_level;
        std::ostringstream m_stream;
        std::source_location m_location;
    };

    inline LogStream Logger::stream(LogLevel level, std::source_location location)
    {
        return LogStream(*this, level, location);
    }
}

// Macros capture the real call site - a default argument would point to the macro location here.
#define SGL_LOG_TRACE(...) SGL::Logger::instance().logAt(SGL::LogLevel::Trace, std::source_location::current(), __VA_ARGS__)
#define SGL_LOG_DEBUG(...) SGL::Logger::instance().logAt(SGL::LogLevel::Debug, std::source_location::current(), __VA_ARGS__)
#define SGL_LOG_INFO(...)  SGL::Logger::instance().logAt(SGL::LogLevel::Info, std::source_location::current(), __VA_ARGS__)
#define SGL_LOG_WARNING(...) SGL::Logger::instance().logAt(SGL::LogLevel::Warning, std::source_location::current(), __VA_ARGS__)
#define SGL_LOG_ERROR(...)   SGL::Logger::instance().logAt(SGL::LogLevel::Error, std::source_location::current(), __VA_ARGS__)
#define SGL_LOG_CRITICAL(...) SGL::Logger::instance().logAt(SGL::LogLevel::Critical, std::source_location::current(), __VA_ARGS__)
