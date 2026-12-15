//
// Tests for the C++23 logging system.
//
#include <catch_amalgamated.hpp>

#include <SGL/Log.hpp>

#include <source_location>
#include <string>
#include <string_view>
#include <vector>

using namespace SGL;

namespace
{
    struct Record
    {
        LogLevel level{LogLevel::Trace};
        std::string text;
    };

    std::unique_ptr<CallbackSink> recordingSink(std::vector<Record>& target)
    {
        return std::make_unique<CallbackSink>([&target](LogLevel level, std::string_view text) {
            target.push_back({level, std::string(text)});
        });
    }
}

TEST_CASE("Logger formats arguments and discards messages below the level", "[log]")
{
    Logger logger;
    logger.setLevel(LogLevel::Info);
    std::vector<Record> records;
    logger.addSink(recordingSink(records));

    logger.log(LogLevel::Info, "value {} and {}", 42, 3.5);
    logger.log(LogLevel::Debug, "hidden");

    REQUIRE(records.size() == 1);
    CHECK(records[0].level == LogLevel::Info);
    CHECK(records[0].text.find("value 42 and 3.5") != std::string::npos);
}

TEST_CASE("Logger captures the call source location", "[log]")
{
    Logger logger;
    logger.setLevel(LogLevel::Trace);
    std::vector<Record> records;
    logger.addSink(recordingSink(records));

    const auto here = std::source_location::current();
    logger.logAt(LogLevel::Warning, here, "check {}", 7);

    REQUIRE(records.size() == 1);
    CHECK(records[0].level == LogLevel::Warning);
    CHECK(records[0].text.find("test_log.cpp") != std::string::npos);
    CHECK(records[0].text.find("check 7") != std::string::npos);
}

TEST_CASE("Log prefix contains only the source filename", "[log]")
{
    Logger logger;
    logger.setLevel(LogLevel::Trace);
    std::vector<Record> records;
    logger.addSink(recordingSink(records));

    logger.logAt(LogLevel::Info, std::source_location::current(), "path check");

    REQUIRE(records.size() == 1);
    CHECK(records[0].text.find("test_log.cpp") != std::string::npos);
    CHECK(records[0].text.find('/') == std::string::npos);
    CHECK(records[0].text.find('\\') == std::string::npos);
}

TEST_CASE("LogStream writes via stream operator", "[log]")
{
    Logger logger;
    logger.setLevel(LogLevel::Trace);
    std::vector<Record> records;
    logger.addSink(recordingSink(records));

    logger.stream(LogLevel::Error) << "Stream " << 7 << " done";

    REQUIRE(records.size() == 1);
    CHECK(records[0].level == LogLevel::Error);
    CHECK(records[0].text.find("Stream 7 done") != std::string::npos);
}
