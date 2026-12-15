//
// Logger implementation: uniform prefix and thread-safe sink output.
//
#include <SGL/Log.hpp>

#include <chrono>

namespace SGL
{
    namespace
    {
        [[nodiscard]] std::string_view sourceFileName(const char* path) noexcept
        {
            if (!path)
            {
                return {};
            }
            const std::string_view full(path);
            const auto slash = full.find_last_of("/\\");
            return slash == std::string_view::npos ? full : full.substr(slash + 1);
        }
    }

    Logger::Logger() : m_level(static_cast<LogLevel>(SGL_LOG_MIN_LEVEL)) {}

    Logger& Logger::instance()
    {
        static Logger logger;
        return logger;
    }

    void Logger::addSink(std::unique_ptr<ILogSink> sink)
    {
        if (!sink)
        {
            return;
        }
        std::scoped_lock lock(m_mutex);
        m_sinks.push_back(std::move(sink));
    }

    void Logger::clearSinks() noexcept
    {
        std::scoped_lock lock(m_mutex);
        m_sinks.clear();
    }

    void Logger::write(LogLevel level, std::string_view message, const std::source_location& location)
    {
        if (level == LogLevel::Off || static_cast<u8>(level) < static_cast<u8>(m_level))
        {
            return;
        }

        const auto now = std::chrono::system_clock::now();
        const std::string prefix = std::format("[{:%Y-%m-%d %H:%M:%S}] [{:^7}] {}:{} ",
                                               now, levelName(level), sourceFileName(location.file_name()),
                                               location.line());
        std::string line;
        line.reserve(prefix.size() + message.size());
        line.append(prefix);
        line.append(message);

        std::scoped_lock lock(m_mutex);
        for (const auto& sink : m_sinks)
        {
            sink->write(level, line);
        }
    }
}
