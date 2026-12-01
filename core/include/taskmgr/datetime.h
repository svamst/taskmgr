#pragma once

#include <taskmgr/task.h>

#include <chrono>
#include <optional>
#include <string>
#include <string_view>

namespace taskmgr {
    inline constexpr std::chrono::minutes default_due_time =
        std::chrono::hours{23} + std::chrono::minutes{59};

    std::optional<std::chrono::year_month_day> parse_date(std::string_view text);

    std::optional<std::chrono::minutes> parse_time(std::string_view text);

    std::optional<TimePoint> parse_due(std::string_view text);

    TimePoint to_time_point(std::chrono::year_month_day date, std::chrono::minutes time);
    
    std::string format_due(TimePoint tp);
    std::string format_date(TimePoint tp);
    std::string format_time(TimePoint tp);
    std::chrono::year_month_day local_date(TimePoint tp);

    TimePoint now();

    enum class DueState {
        upcoming,
        today,
        overdue,
    };

    DueState due_state(TimePoint due, TimePoint now);
}