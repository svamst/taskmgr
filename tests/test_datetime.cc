#include <taskmgr/datetime.h>

#include <doctest/doctest.h>

using namespace std::chrono;
using namespace taskmgr;

TEST_CASE("parse_date accepts dd.mm.yy") {
    CHECK(parse_date("03.12.26") == year_month_day{year{2026}, month{12}, day{3}});
    CHECK(parse_date("3.12.26") == year_month_day{year{2026}, month{12}, day{3}});
    CHECK(parse_date("31.1.27") == year_month_day{year{2027}, month{1}, day{31}});
    CHECK(parse_date("  03.12.26  ") == year_month_day{year{2026}, month{12}, day{3}});
}

TEST_CASE("parse_date knows month lengths and leap years") {
    CHECK(parse_date("29.02.28").has_value());
    CHECK_FALSE(parse_date("29.02.27").has_value());
    CHECK_FALSE(parse_date("31.02.26").has_value());
    CHECK_FALSE(parse_date("31.04.26").has_value());
    CHECK_FALSE(parse_date("00.01.26").has_value());
    CHECK_FALSE(parse_date("01.13.26").has_value());
    CHECK_FALSE(parse_date("01.00.26").has_value());
}

TEST_CASE("parse_date rejects malformed input") {
    CHECK_FALSE(parse_date("").has_value());
    CHECK_FALSE(parse_date("03.12").has_value());
    CHECK_FALSE(parse_date("03.12.2026").has_value());
    CHECK_FALSE(parse_date("03.12.26.1").has_value());
    CHECK_FALSE(parse_date("003.12.26").has_value());
    CHECK_FALSE(parse_date("03-12-26").has_value());
    CHECK_FALSE(parse_date("+3.12.26").has_value());
    CHECK_FALSE(parse_date("3a.12.26").has_value());
    CHECK_FALSE(parse_date("03.12.26 18:00").has_value());
}

TEST_CASE("parse_time accepts HH:MM in 24h format") {
    CHECK(parse_time("18:00") == hours{18});
    CHECK(parse_time("9:05") == hours{9} + minutes{5});
    CHECK(parse_time("00:00") == minutes{0});
    CHECK(parse_time("23:59") == hours{23} + minutes{59});
}

TEST_CASE("parse_time: empty input means end of day") {
    CHECK(parse_time("") == default_due_time);
    CHECK(parse_time("   ") == default_due_time);
    CHECK(default_due_time == hours{23} + minutes{59});
}

TEST_CASE("parse_time rejects invalid input") {
    CHECK_FALSE(parse_time("24:00").has_value());
    CHECK_FALSE(parse_time("12:60").has_value());
    CHECK_FALSE(parse_time("9:5").has_value());
    CHECK_FALSE(parse_time("1800").has_value());
    CHECK_FALSE(parse_time("18:00:00").has_value());
    CHECK_FALSE(parse_time("6pm").has_value());
    CHECK_FALSE(parse_time("-1:00").has_value());
}

TEST_CASE("parse_due: date with optional time") {
    const auto with_time = parse_due("03.12.26 18:00");
    REQUIRE(with_time.has_value());
    CHECK(format_due(*with_time) == "03.12.26 18:00");

    const auto date_only = parse_due("03.12.26");
    REQUIRE(date_only.has_value());
    CHECK(format_due(*date_only) == "03.12.26 23:59");

    CHECK_FALSE(parse_due("").has_value());
    CHECK_FALSE(parse_due("03.12.26 25:00").has_value());
    CHECK_FALSE(parse_due("31.02.26 18:00").has_value());
}

TEST_CASE("to_time_point and format_* round-trip in local time") {
    const TimePoint tp =
        to_time_point(year_month_day{year{2026}, month{3}, day{1}}, hours{7} + minutes{30});
    CHECK(format_due(tp) == "01.03.26 07:30");
    CHECK(format_date(tp) == "01.03.26");
    CHECK(format_time(tp) == "07:30");
}

TEST_CASE("later local time gives later time point") {
    const auto a = parse_due("03.12.26 18:00");
    const auto b = parse_due("03.12.26 18:01");
    const auto c = parse_due("04.12.26 00:00");
    REQUIRE(a.has_value());
    REQUIRE(b.has_value());
    REQUIRE(c.has_value());
    CHECK(*b - *a == minutes{1});
    CHECK(*a < *c);
}
TEST_CASE("local_date uses local time, not UTC") {
    const auto tp = parse_due("03.12.26 00:30");
    REQUIRE(tp.has_value());
    CHECK(local_date(*tp) == year_month_day{year{2026}, month{12}, day{3}});
}