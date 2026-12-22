#include "logsift/filter.hpp"
#include "logsift/log_entry.hpp"

#include <gtest/gtest.h>

using logsift::FilterOptions;
using logsift::LogEntry;
using logsift::LogLevel;
using logsift::matches_filter;
using logsift::parse_log_line;

TEST(FilterTest, EmptyOptionsPassEverything) {
    const FilterOptions options;
    EXPECT_TRUE(matches_filter(parse_log_line("random line"), options));
    EXPECT_TRUE(matches_filter(parse_log_line("[DEBUG] details"), options));
}

TEST(FilterTest, FiltersByMinimumLogLevel) {
    FilterOptions options;
    options.min_level = LogLevel::Warn;

    EXPECT_FALSE(matches_filter(parse_log_line("[DEBUG] debug info"), options));
    EXPECT_FALSE(matches_filter(parse_log_line("[INFO] server started"), options));
    EXPECT_FALSE(matches_filter(parse_log_line("unstructured continuation line"), options));
    EXPECT_TRUE(matches_filter(parse_log_line("[WARN] high memory usage"), options));
    EXPECT_TRUE(matches_filter(parse_log_line("[ERROR] connection lost"), options));
    EXPECT_TRUE(matches_filter(parse_log_line("[FATAL] out of memory"), options));
}

TEST(FilterTest, FiltersBySubstringCaseSensitive) {
    FilterOptions options;
    options.contains = "Database";

    EXPECT_TRUE(matches_filter(parse_log_line("[ERROR] Database timeout"), options));
    EXPECT_FALSE(matches_filter(parse_log_line("[ERROR] database timeout"), options));
}

TEST(FilterTest, FiltersBySubstringIgnoreCase) {
    FilterOptions options;
    options.contains = "database";
    options.ignore_case = true;

    EXPECT_TRUE(matches_filter(parse_log_line("[ERROR] DATABASE timeout"), options));
    EXPECT_FALSE(matches_filter(parse_log_line("[ERROR] cache miss"), options));
}

TEST(FilterTest, CombinesLevelAndSubstringFilters) {
    FilterOptions options;
    options.min_level = LogLevel::Error;
    options.contains = "timeout";

    EXPECT_FALSE(matches_filter(parse_log_line("[WARN] request timeout"), options));
    EXPECT_FALSE(matches_filter(parse_log_line("[ERROR] invalid token"), options));
    EXPECT_TRUE(matches_filter(parse_log_line("[ERROR] request timeout"), options));
}