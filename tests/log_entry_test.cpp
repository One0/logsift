#include "logsift/log_entry.hpp"

#include <gtest/gtest.h>

using logsift::LogEntry;
using logsift::LogLevel;
using logsift::parse_level;
using logsift::parse_log_line;
using logsift::to_string;

TEST(LogEntryTest, ParsesTimestampBracketedLevelAndMessage) {
    const std::string_view line = "2026-12-23T00:07:00Z [ERROR] Database connection failed";
    const LogEntry entry = parse_log_line(line);

    EXPECT_EQ(entry.timestamp, "2026-12-23T00:07:00Z");
    EXPECT_EQ(entry.level, LogLevel::Error);
    EXPECT_EQ(entry.message, "Database connection failed");
    EXPECT_EQ(entry.raw, line);
}

TEST(LogEntryTest, ParsesTimestampUnbracketedLevelCaseInsensitive) {
    const LogEntry entry = parse_log_line("2026-12-23T00:07:00Z warning Disk space low");

    EXPECT_EQ(entry.timestamp, "2026-12-23T00:07:00Z");
    EXPECT_EQ(entry.level, LogLevel::Warn);
    EXPECT_EQ(entry.message, "Disk space low");
}

TEST(LogEntryTest, ParsesLevelWithoutTimestamp) {
    const LogEntry entry = parse_log_line("[info] Server listening on port 8080");

    EXPECT_TRUE(entry.timestamp.empty());
    EXPECT_EQ(entry.level, LogLevel::Info);
    EXPECT_EQ(entry.message, "Server listening on port 8080");
}

TEST(LogEntryTest, HandlesUnstructuredLineAsUnknown) {
    const LogEntry entry = parse_log_line("    at handler.cpp:42");

    EXPECT_TRUE(entry.timestamp.empty());
    EXPECT_EQ(entry.level, LogLevel::Unknown);
    EXPECT_EQ(entry.message, "at handler.cpp:42");
}

TEST(LogEntryTest, HandlesEmptyAndWhitespaceLines) {
    const LogEntry empty = parse_log_line("");
    EXPECT_EQ(empty.level, LogLevel::Unknown);
    EXPECT_TRUE(empty.message.empty());

    const LogEntry spaces = parse_log_line("   \t  ");
    EXPECT_EQ(spaces.level, LogLevel::Unknown);
    EXPECT_TRUE(spaces.message.empty());
}

TEST(LogEntryTest, LevelAliasesAndToString) {
    EXPECT_EQ(parse_level("ERR"), LogLevel::Error);
    EXPECT_EQ(parse_level("[CRITICAL]"), LogLevel::Fatal);
    EXPECT_FALSE(parse_level("SOMETHING").has_value());
    EXPECT_EQ(to_string(LogLevel::Warn), "WARN");
}

TEST(LogEntryTest, ParsesStandardJsonLogLine) {
    const std::string_view line =
        R"({"timestamp":"2026-12-23T01:38:00Z","level":"ERROR","message":"Database timeout"})";
    const LogEntry entry = parse_log_line(line);

    EXPECT_EQ(entry.timestamp, "2026-12-23T01:38:00Z");
    EXPECT_EQ(entry.level, LogLevel::Error);
    EXPECT_EQ(entry.message, "Database timeout");
    EXPECT_EQ(entry.raw, line);
}

TEST(LogEntryTest, ParsesJsonLogLineWithAliasKeysAndNestedMeta) {
    const std::string_view line =
        R"({"ts": "2026-12-23T01:39:00Z", "meta": {"id": 42}, "lvl": "warning", "msg": "Slow query"})";
    const LogEntry entry = parse_log_line(line);

    EXPECT_EQ(entry.timestamp, "2026-12-23T01:39:00Z");
    EXPECT_EQ(entry.level, LogLevel::Warn);
    EXPECT_EQ(entry.message, "Slow query");
}

TEST(LogEntryTest, FallsBackGracefullyOnMalformedJson) {
    const std::string_view line = R"({"broken": "missing end quote)";
    const LogEntry entry = parse_log_line(line);

    EXPECT_EQ(entry.level, LogLevel::Unknown);
    EXPECT_EQ(entry.message, line);
}
