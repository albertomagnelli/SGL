//
// Shared command-line options and startup logic for all examples.
//
#pragma once

#include <SGL/Core.hpp>

#include <optional>

struct ExampleOptions
{
    i32 frames{120};
    SGL::GlProfile profile{SGL::GlProfile::Core};
    i32 major{4};
    i32 minor{6};
    i32 samples{0};
    i32 delayMs{0};
    bool debug{true};
    bool help{false};
    bool rumble{false};
    SGL::LogLevel logLevel{SGL::LogLevel::Info};
};

[[nodiscard]] std::optional<ExampleOptions> ParseExampleOptions(i32 argc, char** argv);
[[nodiscard]] bool StartExample(const ExampleOptions& options, const char* title);
void PrintSummary(const ExampleOptions& options, f64 durationMs);
