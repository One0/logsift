#include "logsift/stats.hpp"

#include <gtest/gtest.h>
#include <sstream>

using logsift::LogLevel;
using logsift::LogStats;

TEST(StatsTest, StartsEmpty) {
    const LogStats stats;
    EXPECT_EQ(stats.total_lines(), 0U);
    EXPECT_EQ(stats.count_for(LogLevel::Error), 0U);
    EXPECT_TRUE(stats.top_errors().empty());
}

TEST(StatsTest, CountsLinesByLevel) {
    LogStats stats;
    stats.record(LogLevel::Info, "started");
    stats.record(LogLevel::Warn, "slow query");
    stats.record(LogLevel::Error, "db down");
    stats.record(LogLevel::Fatal, "out of memory");
    stats.record(LogLevel::Unknown, "stack trace line");

    EXPECT_EQ(stats.total_lines(), 5U);
    EXPECT_EQ(stats.count_for(LogLevel::Info), 1U);
    EXPECT_EQ(stats.count_for(LogLevel::Warn), 1U);
    EXPECT_EQ(stats.count_for(LogLevel::Error), 1U);
    EXPECT_EQ(stats.count_for(LogLevel::Fatal), 1U);
    EXPECT_EQ(stats.count_for(LogLevel::Unknown), 1U);
    EXPECT_EQ(stats.count_for(LogLevel::Debug), 0U);
}

TEST(StatsTest, ReturnsTopErrorsSortedByCountThenAlphabetically) {
    LogStats stats;
    stats.record(LogLevel::Error, "timeout");
    stats.record(LogLevel::Error, "auth failed");
    stats.record(LogLevel::Error, "timeout");
    stats.record(LogLevel::Fatal, "disk full");
    stats.record(LogLevel::Error, "auth failed");
    stats.record(LogLevel::Info, "timeout"); // INFO nie powinno trafić do top_errors.

    const auto top = stats.top_errors(2);
    ASSERT_EQ(top.size(), 2U);
    EXPECT_EQ(top[0].first, "auth failed");
    EXPECT_EQ(top[0].second, 2U);
    EXPECT_EQ(top[1].first, "timeout");
    EXPECT_EQ(top[1].second, 2U);
}

TEST(StatsTest, FormatsReadableSummaryOutput) {
    LogStats stats;
    stats.record(LogLevel::Info, "ok");
    stats.record(LogLevel::Error, "connection lost");
    stats.record(LogLevel::Error, "connection lost");

    std::ostringstream oss;
    stats.print(oss);
    const std::string output = oss.str();

    EXPECT_NE(output.find("Total lines: 3"), std::string::npos);
    EXPECT_NE(output.find("ERROR: 2"), std::string::npos);
    EXPECT_NE(output.find("[2x] connection lost"), std::string::npos);
}

TEST(StatsTest, MergesStatsFromMultipleWorkers) {
    LogStats a;
    a.record(LogLevel::Info, "started");
    a.record(LogLevel::Error, "timeout");

    LogStats b;
    b.record(LogLevel::Error, "timeout");
    b.record(LogLevel::Warn, "high load");

    a.merge(b);

    EXPECT_EQ(a.total_lines(), 4U);
    EXPECT_EQ(a.count_for(LogLevel::Info), 1U);
    EXPECT_EQ(a.count_for(LogLevel::Warn), 1U);
    EXPECT_EQ(a.count_for(LogLevel::Error), 2U);

    const auto top = a.top_errors(1);
    ASSERT_EQ(top.size(), 1U);
    EXPECT_EQ(top[0].first, "timeout");
    EXPECT_EQ(top[0].second, 2U);
}
