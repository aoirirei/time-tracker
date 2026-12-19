#include "services/TimerRules.h"
#include <gtest/gtest.h>

namespace time_tracker {
namespace {
template<class F>
void expectConflict(F operation) {
    try {
        operation();
        FAIL() << "Expected HTTP 409";
    } catch (const ApiError& error) {
        EXPECT_EQ(error.status, drogon::k409Conflict);
    }
}

TEST(Timer, StartIdle) { EXPECT_NO_THROW(validateStart(false, false, false, false)); }
TEST(Timer, ResumePaused) { EXPECT_NO_THROW(validateStart(true, true, false, false)); }
TEST(Timer, RejectCompleted) {
    expectConflict([] { validateStart(false, false, true, false); });
}
TEST(Timer, RejectRunning) {
    expectConflict([] { validateStart(false, false, false, true); });
}
TEST(Timer, RejectResumeWhileRunning) {
    expectConflict([] { validateStart(true, true, false, true); });
}
TEST(Timer, RejectStartPaused) {
    expectConflict([] { validateStart(false, true, false, false); });
}
TEST(Timer, RejectResumeIdle) {
    expectConflict([] { validateStart(true, false, false, false); });
}

constexpr auto start = "2026-01-01T00:00:00Z";
constexpr auto now = "2026-01-01T00:00:00.000001Z";
TEST(Interval, OneMicrosecondEndingNow) { EXPECT_NO_THROW(validRange(start, now, now)); }
TEST(Interval, SameInstantAcrossZones) {
    EXPECT_THROW(validRange(start, "2026-01-01T03:00:00+03:00", now), ApiError);
}
TEST(Interval, Reversed) { EXPECT_THROW(validRange(now, start, now), ApiError); }
TEST(Interval, Future) { EXPECT_THROW(validRange(start, now, start), ApiError); }
TEST(Interval, AcrossMidnight) {
    EXPECT_NO_THROW(validRange("2025-12-31T23:59:59Z", start, now));
}

TEST(Clock, Epoch) { EXPECT_EQ(timestampMicros("1970-01-01T00:00:00Z"), 0); }
TEST(Clock, WestOffset) { EXPECT_EQ(timestampMicros("1969-12-31T19:00:00-05:00"), 0); }
TEST(Clock, EastLimit) { EXPECT_EQ(timestampMicros("1970-01-01T14:00:00+14:00"), 0); }
TEST(Clock, Fraction) { EXPECT_EQ(timestampMicros("1970-01-01T00:00:00.12Z"), 120000); }
TEST(Clock, LeapYear) { EXPECT_NO_THROW(validDate("2024-02-29")); }
TEST(Clock, NonLeapCentury) { EXPECT_THROW(validDate("2100-02-29"), ApiError); }
TEST(Clock, InvalidMonthLength) { EXPECT_THROW(validDate("2026-04-31"), ApiError); }
TEST(Clock, ReservedYear) { EXPECT_THROW(validDate("9999-01-01"), ApiError); }

class InvalidTimestamp : public testing::TestWithParam<const char*> {};
TEST_P(InvalidTimestamp, Reject) { EXPECT_THROW(timestampMicros(GetParam()), ApiError); }
INSTANTIATE_TEST_SUITE_P(Clock, InvalidTimestamp, testing::Values(
    "2026-01-01T00:00:00", "2026-01-01T00:00:00.1234567Z",
    "2026-01-01T00:00:00+14:01", "2026-01-01T00:00:00-15:00",
    "2026-01-01T00:00:00+02:60", "2026-01-01T24:00:00Z",
    "2026-01-01T00:60:00Z", "2026-01-01T00:00:60Z",
    "0000-01-01T00:00:00Z", "2026-13-01T00:00:00Z"));

TEST(Account, Normalize) { EXPECT_EQ(validEmail("  A+B@Example.ORG\t"), "a+b@example.org"); }
TEST(Account, LocalPartLimit) {
    EXPECT_NO_THROW(validEmail(std::string(64, 'a') + "@example.org"));
    EXPECT_THROW(validEmail(std::string(65, 'a') + "@example.org"), ApiError);
}
class InvalidEmail : public testing::TestWithParam<const char*> {};
TEST_P(InvalidEmail, Reject) { EXPECT_THROW(validEmail(GetParam()), ApiError); }
INSTANTIATE_TEST_SUITE_P(Account, InvalidEmail, testing::Values(
    "", "no-at", "a@localhost", ".a@example.org", "a.@example.org",
    "a..b@example.org", "a@-example.org", "a b@example.org"));

TEST(Password, UnicodeMinimum) { EXPECT_NO_THROW(validPassword("абвгдежз")); }
TEST(Password, TooShort) { EXPECT_THROW(validPassword("абвгдеж"), ApiError); }
TEST(Password, Maximum) { EXPECT_NO_THROW(validPassword(std::string(20, 'x'))); }
TEST(Password, TooLong) { EXPECT_THROW(validPassword(std::string(21, 'x')), ApiError); }
TEST(Password, EmbeddedZero) { EXPECT_THROW(validPassword(std::string(10, '\0')), ApiError); }

TEST(Title, TrimEdgesOnly) { EXPECT_EQ(validName(" \tМой  проект\n", 11), "Мой  проект"); }
TEST(Title, UnicodeLimit) {
    auto title = std::string(199, 'x') + "я";
    EXPECT_EQ(validName(" " + title, 200), title);
    EXPECT_THROW(validName(title + "я", 200), ApiError);
}
TEST(Title, Blank) { EXPECT_THROW(validName(" \r\n", 200), ApiError); }
TEST(Title, EmbeddedZero) { EXPECT_THROW(validName(std::string("a\0b", 3), 200), ApiError); }
TEST(Request, UppercaseId) { EXPECT_NO_THROW(checkUuid("AAAAAAAA-1234-5678-90AB-123456789012")); }
TEST(Request, BadId) { EXPECT_THROW(checkUuid("bad"), ApiError); }
TEST(Request, UnexpectedField) {
    Json::Value body;
    body["owner"] = "other";
    EXPECT_THROW(allowedFields(body, {"title"}), ApiError);
}
TEST(Request, MissingTitle) { EXPECT_THROW(textField(Json::Value(), "title"), ApiError); }
TEST(Page, Default) { EXPECT_EQ(queryInteger(Json::Value(), "limit", 100, 1, 500), 100); }
TEST(Page, NumericJson) {
    Json::Value query;
    query["limit"] = 1;
    EXPECT_THROW(queryInteger(query, "limit", 100, 1, 500), ApiError);
}
TEST(Page, Boundaries) {
    Json::Value query;
    for (int n : {1, 500}) {
        query["limit"] = std::to_string(n);
        EXPECT_EQ(queryInteger(query, "limit", 100, 1, 500), n);
    }
}
class InvalidLimit : public testing::TestWithParam<const char*> {};
TEST_P(InvalidLimit, Reject) {
    Json::Value query;
    query["limit"] = GetParam();
    EXPECT_THROW(queryInteger(query, "limit", 100, 1, 500), ApiError);
}
INSTANTIATE_TEST_SUITE_P(Page, InvalidLimit, testing::Values(
    "0", "501", "-1", "", "1.5", "10abc", " 2", "99999999999999"));
}
}
