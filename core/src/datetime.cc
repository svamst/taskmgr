#include <taskmgr/datetime.h>
#include <taskmgr/error.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <ctime>

namespace taskmgr {
    namespace {
        using namespace std::chrono;

        std::string_view trim(std::string_view text) {
            constexpr std::string_view spaces = " \t\r\n";
            const auto first = text.find_first_not_of(spaces);
            if (first == std::string_view::npos) {
                return {};
            }
            const auto last = text.find_last_not_of(spaces);
            return text.substr(first, last - first + 1);
        }

        bool is_digit(char c) {
            return c >= '0' && c <= '9';
        }

        std::optional<unsigned> parse_number(std::string_view text, std::size_t min_digits,
                                            std::size_t max_digits) {
            if (text.size() < min_digits || text.size() > max_digits) {
                return std::nullopt;
            }
            if (!std::all_of(text.begin(), text.end(), is_digit)) {
                return std::nullopt;
            }
            unsigned value = 0;
            std::from_chars(text.data(), text.data() + text.size(), value);
            return value;
        }

        template <std::size_t N>
        std::optional<std::array<std::string_view, N>> split_exact(std::string_view text, char sep) {
            std::array<std::string_view, N> parts{};
            for (std::size_t i = 0; i < N; ++i) {
                const auto pos = text.find(sep);
                if (i + 1 == N) {
                    if (pos != std::string_view::npos) {
                        return std::nullopt;
                    }
                    parts[i] = text;
                } else {
                    if (pos == std::string_view::npos) {
                        return std::nullopt;
                    }
                    parts[i] = text.substr(0, pos);
                    text.remove_prefix(pos + 1);
                }
            }
            return parts;
        }

        std::tm local_tm(TimePoint tp) {
            const std::time_t t = system_clock::to_time_t(tp);
            std::tm tm{};
            if (localtime_r(&t, &tm) == nullptr) {
                throw Error("cannot convert time to local time");
            }
            return tm;
        }

        std::string format_tm(TimePoint tp, const char* format) {
            const std::tm tm = local_tm(tp);
            std::array<char, 32> buffer{};
            const std::size_t length = std::strftime(buffer.data(), buffer.size(), format, &tm);
            return {buffer.data(), length};
        }
    }

    std::optional<year_month_day> parse_date(std::string_view text) {
        const auto parts = split_exact<3>(trim(text), '.');
        if (!parts) {
            return std::nullopt;
        }
        const auto d = parse_number((*parts)[0], 1, 2);
        const auto m = parse_number((*parts)[1], 1, 2);
        const auto y = parse_number((*parts)[2], 2, 2);
        if (!d || !m || !y) {
            return std::nullopt;
        }
        
        const year_month_day date{year{2000 + static_cast<int>(*y)}, month{*m}, day{*d}};
        if (!date.ok()) {
            return std::nullopt;
        }
        return date;
    }

    std::optional<minutes> parse_time(std::string_view text) {
        text = trim(text);
        if (text.empty()) {
            return default_due_time;
        }
        const auto parts = split_exact<2>(text, ':');
        if (!parts) {
            return std::nullopt;
        }
        const auto h = parse_number((*parts)[0], 1, 2);
        const auto m = parse_number((*parts)[1], 2, 2);
        if (!h || !m || *h > 23 || *m > 59) {
            return std::nullopt;
        }
        return hours{*h} + minutes{*m};
    }

    std::optional<TimePoint> parse_due(std::string_view text) {
        text = trim(text);
        const auto space = text.find_first_of(" \t");
        const std::string_view date_part = text.substr(0, space);
        const std::string_view time_part =
            space == std::string_view::npos ? std::string_view{} : text.substr(space);

        const auto date = parse_date(date_part);
        const auto time = parse_time(time_part);
        if (!date || !time) {
            return std::nullopt;
        }
        return to_time_point(*date, *time);
    }

    TimePoint to_time_point(year_month_day date, minutes time) {
        const hh_mm_ss<minutes> hm{time};
        std::tm tm{};
        tm.tm_year = static_cast<int>(date.year()) - 1900;
        tm.tm_mon = static_cast<int>(static_cast<unsigned>(date.month())) - 1;
        tm.tm_mday = static_cast<int>(static_cast<unsigned>(date.day()));
        tm.tm_hour = static_cast<int>(hm.hours().count());
        tm.tm_min = static_cast<int>(hm.minutes().count());
        tm.tm_isdst = -1;

        const std::time_t t = std::mktime(&tm);
        if (t == static_cast<std::time_t>(-1)) {
            throw Error("cannot convert local time to a timestamp");
        }
        return time_point_cast<seconds>(system_clock::from_time_t(t));
    }

    std::string format_due(TimePoint tp) {
        return format_tm(tp, "%d.%m.%y %H:%M");
    }
    std::string format_date(TimePoint tp) {
        return format_tm(tp, "%d.%m.%y");
    }
    std::string format_time(TimePoint tp) {
        return format_tm(tp, "%H:%M");
    }

    year_month_day local_date(TimePoint tp) {
        const std::tm tm = local_tm(tp);
        return year{tm.tm_year + 1900} / month{static_cast<unsigned>(tm.tm_mon + 1)} /
            day{static_cast<unsigned>(tm.tm_mday)};
    }

    TimePoint now() {
        return floor<seconds>(system_clock::now());
    }

        DueState due_state(TimePoint due, TimePoint now) {
        if (due < now) {
            return DueState::overdue;
        }
        if (local_date(due) == local_date(now)) {
            return DueState::today;
        }
        return DueState::upcoming;
    }
}