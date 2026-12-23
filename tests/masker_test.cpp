#include "logsift/masker.hpp"

#include <gtest/gtest.h>

using logsift::mask_secrets;

TEST(MaskerTest, LeavesNormalLogLineUntouched) {
    const std::string_view line = "2026-12-23T00:50:00Z [INFO] Server listening on port 8080";
    EXPECT_EQ(mask_secrets(line), line);
}

TEST(MaskerTest, MasksBearerToken) {
    EXPECT_EQ(mask_secrets("Authorization: Bearer eyJhbGciOiJIUzI1NiJ9.abc.def"),
              "Authorization: Bearer [REDACTED]");
}

TEST(MaskerTest, MasksKeyValueSecretsInQueryAndText) {
    EXPECT_EQ(mask_secrets("GET /login?user=admin&password=superSecret123&mode=1"),
              "GET /login?user=admin&password=[REDACTED]&mode=1");
    EXPECT_EQ(mask_secrets("config api_key=sk_live_99999 loaded"),
              "config api_key=[REDACTED] loaded");
}

TEST(MaskerTest, MasksQuotedJsonSecret) {
    EXPECT_EQ(mask_secrets(R"({"user":"jan","token": "abc-123-xyz"})"),
              R"({"user":"jan","token": "[REDACTED]"})");
}

TEST(MaskerTest, MasksEmailAddresses) {
    EXPECT_EQ(mask_secrets("Login failed for jan.kowalski@example.com."),
              "Login failed for [REDACTED_EMAIL].");
}

TEST(MaskerTest, DoesNotMaskPartialWords) {
    const std::string_view line = "Visiting the secretariat office";
    EXPECT_EQ(mask_secrets(line), line);
}