#include "logsift/processor.hpp"

#include <gtest/gtest.h>
#include <sstream>
#include <string>

using logsift::LogLevel;
using logsift::process_buffer;
using logsift::ProcessOptions;

TEST(ProcessorTest, PreservesOrderAndFiltersLines) {
    const std::string data =
        "2026-12-23T01:00:00Z [INFO] first\n"
        "2026-12-23T01:00:01Z [ERROR] second\n"
        "2026-12-23T01:00:02Z [WARN] third\n"
        "2026-12-23T01:00:03Z [ERROR] fourth\n";

    ProcessOptions options;
    options.filter.min_level = LogLevel::Error;

    std::ostringstream out;
    process_buffer(data, out, options);

    EXPECT_EQ(out.str(),
              "2026-12-23T01:00:01Z [ERROR] second\n"
              "2026-12-23T01:00:03Z [ERROR] fourth\n");
}

TEST(ProcessorTest, HandlesEmptyInputInStatsMode) {
    ProcessOptions options;
    options.stats_mode = true;

    std::ostringstream out;
    process_buffer("", out, options);

    EXPECT_NE(out.str().find("Total lines: 0"), std::string::npos);
}

TEST(ProcessorTest, LargeBufferProducesIdenticalStatsSingleAndMultiThreaded) {
    // Tworzymy bufor powyżej 1 MiB, aby uruchomić ścieżkę wielowątkową.
    std::string data;
    data.reserve(2U * 1024U * 1024U);
    for (int i = 0; i < 25000; ++i) {
        if (i % 5 == 0) {
            data += "2026-12-23T01:00:00Z [ERROR] DB connection timeout\n";
        } else {
            data += "2026-12-23T01:00:00Z [INFO] Handled request cleanly\n";
        }
    }

    ProcessOptions single_opts;
    single_opts.stats_mode = true;
    single_opts.threads = 1;

    ProcessOptions multi_opts;
    multi_opts.stats_mode = true;
    multi_opts.threads = 4;

    std::ostringstream single_out;
    std::ostringstream multi_out;
    process_buffer(data, single_out, single_opts);
    process_buffer(data, multi_out, multi_opts);

    EXPECT_EQ(single_out.str(), multi_out.str());
    EXPECT_NE(multi_out.str().find("Total lines: 25000"), std::string::npos);
    EXPECT_NE(multi_out.str().find("ERROR: 5000"), std::string::npos);
}
