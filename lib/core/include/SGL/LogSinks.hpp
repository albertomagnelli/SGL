//
// Predefined log sinks: console, file, platform debug output, and callback.
//
#pragma once

#include <SGL/Log.hpp>

#include <cstdio>
#include <fstream>
#include <string>
#include <string_view>

namespace SGL
{
    class ConsoleSink final : public ILogSink
    {
    public:
        // Writes a colorized line based on the log level.
        void write(LogLevel level, std::string_view message) override;
    };

    class FileSink final : public ILogSink
    {
    public:
        explicit FileSink(std::string path) : m_path(std::move(path)) {}
        void write(LogLevel, std::string_view message) override;

    private:
        std::string m_path;
        std::ofstream m_stream;
    };

    class PlatformDebugSink final : public ILogSink
    {
    public:
        void write(LogLevel level, std::string_view message) override;
    };
}
