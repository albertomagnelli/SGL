//
// Implementation of the shared example helper.
//
#include "Example.hpp"

#include <SGL/LogSinks.hpp>

#include <chrono>
#include <cstring>
#include <iostream>
#include <string>

namespace
{
    [[nodiscard]] bool parseNumber(const char* text, i32& target) noexcept
    {
        if (!text || !*text)
        {
            return false;
        }
        try
        {
            std::size_t consumed = 0;
            const long value = std::stol(text, &consumed);
            if (consumed != std::strlen(text) || value < 0 || value > 1000000)
            {
                return false;
            }
            target = static_cast<i32>(value);
            return true;
        }
        catch (...)
        {
            return false;
        }
    }
}

std::optional<ExampleOptions> ParseExampleOptions(i32 argc, char** argv)
{
    ExampleOptions options;
    for (i32 index = 1; index < argc; ++index)
    {
        const char* arg = argv[index];
        if (std::strcmp(arg, "--help") == 0 || std::strcmp(arg, "-h") == 0)
        {
            options.help = true;
        }
        else if (std::strcmp(arg, "--frames") == 0 && index + 1 < argc)
        {
            if (!parseNumber(argv[++index], options.frames))
            {
                SGL_LOG_ERROR("--frames expects a positive number");
                return std::nullopt;
            }
        }
        else if (std::strcmp(arg, "--profile") == 0 && index + 1 < argc)
        {
            const char* profile = argv[++index];
            if (std::strcmp(profile, "core") == 0)
            {
                options.profile = SGL::GlProfile::Core;
            }
            else if (std::strcmp(profile, "compatibility") == 0 || std::strcmp(profile, "compat") == 0)
            {
                options.profile = SGL::GlProfile::Compatibility;
            }
            else
            {
                SGL_LOG_ERROR("--profile expects core or compatibility");
                return std::nullopt;
            }
        }
        else if (std::strcmp(arg, "--gl-major") == 0 && index + 1 < argc)
        {
            if (!parseNumber(argv[++index], options.major))
            {
                return std::nullopt;
            }
        }
        else if (std::strcmp(arg, "--gl-minor") == 0 && index + 1 < argc)
        {
            if (!parseNumber(argv[++index], options.minor))
            {
                return std::nullopt;
            }
        }
        else if (std::strcmp(arg, "--samples") == 0 && index + 1 < argc)
        {
            if (!parseNumber(argv[++index], options.samples))
            {
                return std::nullopt;
            }
        }
        else if (std::strcmp(arg, "--delay-ms") == 0 && index + 1 < argc)
        {
            if (!parseNumber(argv[++index], options.delayMs))
            {
                return std::nullopt;
            }
        }
        else if (std::strcmp(arg, "--no-debug") == 0)
        {
            options.debug = false;
        }
        else if (std::strcmp(arg, "--rumble") == 0)
        {
            options.rumble = true;
        }
        else if (std::strcmp(arg, "--log-level") == 0 && index + 1 < argc)
        {
            const char* level = argv[++index];
            if (std::strcmp(level, "trace") == 0) options.logLevel = SGL::LogLevel::Trace;
            else if (std::strcmp(level, "debug") == 0) options.logLevel = SGL::LogLevel::Debug;
            else if (std::strcmp(level, "info") == 0) options.logLevel = SGL::LogLevel::Info;
            else if (std::strcmp(level, "warning") == 0) options.logLevel = SGL::LogLevel::Warning;
            else if (std::strcmp(level, "error") == 0) options.logLevel = SGL::LogLevel::Error;
            else
            {
                SGL_LOG_ERROR("Unknown log level {}", level);
                return std::nullopt;
            }
        }
        else
        {
            SGL_LOG_WARNING("Unknown option {}", arg);
        }
    }
    return options;
}

bool StartExample(const ExampleOptions& options, const char* title)
{
    SGL::Logger::instance().setLevel(options.logLevel);
    SGL::Logger::instance().addSink(std::make_unique<SGL::ConsoleSink>());

    if (options.help)
    {
        std::cout << "Options: --frames N --profile core|compatibility --gl-major N --gl-minor N"
                     " --samples N --delay-ms N --no-debug --rumble --log-level trace|debug|info|warning|error --help\n";
        return false;
    }

    SGL::WindowConfig config;
    config.width = 800;
    config.height = 600;
    config.title = title;
    config.profile = options.profile;
    config.glVersion = {options.major, options.minor};
    config.samples = options.samples;
    config.debugContext = options.debug;
    return SGL::CreateWindow(config);
}

void PrintSummary(const ExampleOptions& options, f64 durationMs)
{
    const auto version = SGL::GetGlVersion();
    SGL_LOG_INFO("Summary: {} frames in {:.2f} ms, OpenGL {}.{}, profile {}, window {}x{}",
                 options.frames, durationMs, version.major, version.minor,
                 SGL::GetGlProfile() == SGL::GlProfile::Core ? "Core" : "Compatibility",
                 SGL::GetWindowSize().x, SGL::GetWindowSize().y);
}
