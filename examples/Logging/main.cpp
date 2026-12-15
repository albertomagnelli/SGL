//
// Example: logger with all levels, format_string, stream style, and sinks.
//
#include "Example.hpp"

#include <SGL/Log.hpp>
#include <SGL/LogSinks.hpp>

#include <chrono>
#include <iostream>
#include <thread>

int main(int argc, char** argv)
{
    using namespace SGL;
    const auto options = ParseExampleOptions(argc, argv);
    if (!options || options->help)
    {
        return 0;
    }

    Logger& logger = Logger::instance();
    logger.setLevel(LogLevel::Trace);
    logger.addSink(std::make_unique<FileSink>("sgl_logging_example.log"));
    logger.addSink(std::make_unique<CallbackSink>([](LogLevel level, std::string_view text) {
        if (level >= LogLevel::Warning)
        {
            std::cout << "Sink sees: " << text << '\n';
        }
    }));

    // Asynchronous sink with C++23 jthread and stop_token.
    std::jthread background([&logger](std::stop_token token) {
        i32 counter = 0;
        while (!token.stop_requested() && counter < 3)
        {
            logger.logAt(LogLevel::Debug, std::source_location::current(),
                         "Background {}", ++counter);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    });

    SGL_LOG_TRACE("Trace with {} and {}", 1, 2.5);
    SGL_LOG_DEBUG("Debug with source_location");
    SGL_LOG_INFO("Info: {}", "format_string");
    SGL_LOG_WARNING("Warning: {}", 42);
    SGL_LOG_ERROR("Error: {}", "Test");
    logger.stream(LogLevel::Info) << "Stream style " << 7 << " done";

    for (i32 frame = 0; frame < options->frames; ++frame)
    {
        if (frame % 20 == 0)
        {
            SGL_LOG_INFO("Frame {}", frame);
        }
    }
    background.request_stop();
    background.join();
    SGL_LOG_INFO("Logging example finished");
    return 0;
}
