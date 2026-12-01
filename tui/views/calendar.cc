#include "../views.h"

#include <taskmgr/datetime.h>

#include <ftxui/screen/color.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <string>
#include <utility>
#include <vector>

namespace taskmgr::tui {
    namespace {
        using namespace ftxui;
        using namespace std::chrono;

        constexpr std::array<std::string_view, 7> weekday_names = {"Mon", "Tue", "Wed", "Thu",
                                                                   "Fri", "Sat", "Sun"};
        int column_width(int screen_width) { return std::max(4, (screen_width - 6) / 7); }

        Element column(Element element, int width, bool last) {
            return last ? element | flex : element | size(WIDTH, EQUAL, width);
        }

        constexpr std::array<std::string_view, 12> month_names = {
            "January", "February", "March",     "April",   "May",      "June",
            "July",    "August",   "September", "October", "November", "December"};

        sys_days monday_of(sys_days day) {
            return day - days{weekday{day}.iso_encoding() - 1};
        }

        std::string_view weekday_name(sys_days day) {
            return weekday_names[weekday{day}.iso_encoding() - 1];
        }

        Element with_due_color(Element element, const Task& task, TimePoint now) {
            switch (due_state(*task.due, now)) {
            case DueState::overdue:
                return std::move(element) | color(Color::Red);
            case DueState::today:
                return std::move(element) | color(Color::Yellow);
            case DueState::upcoming:
                break;
            }
            return element;
        }

        Element task_line(const Model& model, TaskId id) {
            const Task& task = *model.tree().find(id);
            return hbox({with_due_color(text(format_time(*task.due) + " "), task, model.now()),
                         text(task.title)});
        }

        Element day_panel(const Model& model) {
            const sys_days day = model.day();
            const auto& ids = model.tasks_on(day);

            Elements lines;
            lines.push_back(text(std::string{weekday_name(day)} + " " + format_day(day)) | bold);
            if (ids.empty()) {
                lines.push_back(text("no tasks") | dim);
            }
            for (const TaskId id : ids) {
                const Task& task = *model.tree().find(id);
                Elements cells{task_line(model, id), filler()};
                const auto names = model.categories().names_of(task.categories);
                if (!names.empty()) {
                    std::string joined;
                    for (const std::string& name : names) {
                        joined += joined.empty() ? name : " " + name;
                    }
                    cells.push_back(text(" [" + joined + "]") | color(Color::Cyan));
                }
                lines.push_back(hbox(std::move(cells)));
            }
            return vbox(std::move(lines));
        }

        Element day_header(const Model& model, sys_days day, const std::string& label, bool dimmed) {
            Element header = text(label);
            if (dimmed) {
                header = header | dim;
            }
            if (day == model.today()) {
                header = header | bold | underlined;
            }
            if (day == model.day()) {
                header = header | inverted;
            }
            return header;
        }

        Element render_week(const Model& model, int screen_width) {
            const sys_days monday = monday_of(model.day());
            const int width = column_width(screen_width);

            Elements columns;
            for (int i = 0; i < 7; ++i) {
                const sys_days day = monday + days{i};
                const year_month_day date{day};

                Elements lines;
                lines.push_back(day_header(model, day,
                                           std::string{weekday_names[static_cast<std::size_t>(i)]} +
                                               " " + std::to_string(static_cast<unsigned>(date.day())),
                                           false));
                for (const TaskId id : model.tasks_on(day)) {
                    const Task& task = *model.tree().find(id);
                    lines.push_back(
                        with_due_color(text(format_time(*task.due)), task, model.now()));
                    lines.push_back(text(task.title));
                }
                if (i > 0) {
                    columns.push_back(separator());
                }
                columns.push_back(column(vbox(std::move(lines)), width, i == 6) | yflex);
            }

            const year_month_day first{monday};
            const std::string title =
                "Week of " + format_day(monday) + " (" +
                std::string{month_names[static_cast<unsigned>(first.month()) - 1]} + ")";
            return vbox({text(title) | bold | center, separator(), hbox(std::move(columns)) | flex,
                         separator(), day_panel(model)});
        }

        Element render_month(const Model& model, int screen_width) {
            const year_month_day selected{model.day()};
            const year_month month{selected.year(), selected.month()};
            const sys_days first = sys_days{month / day{1}};
            const sys_days start = monday_of(first);

            const int width = column_width(screen_width);

            Elements header;
            for (std::size_t i = 0; i < weekday_names.size(); ++i) {
                if (i > 0) {
                    header.push_back(separator());
                }
                header.push_back(column(text(std::string{weekday_names[i]}) | dim | center, width,
                                        i + 1 == weekday_names.size()));
            }

            Elements weeks{hbox(std::move(header)), separator()};
            for (int week = 0; week < 6; ++week) {
                Elements cells;
                for (int weekday_index = 0; weekday_index < 7; ++weekday_index) {
                    const sys_days day = start + days{week * 7 + weekday_index};
                    const year_month_day date{day};
                    const bool other_month = date.month() != selected.month();

                    Elements lines;
                    lines.push_back(day_header(
                        model, day, std::to_string(static_cast<unsigned>(date.day())), other_month));

                    const auto& ids = model.tasks_on(day);
                    for (std::size_t i = 0; i < ids.size() && i < 2; ++i) {
                        lines.push_back(text(model.tree().find(ids[i])->title) |
                                        (other_month ? dim : nothing));
                    }
                    if (ids.size() > 2) {
                        lines.push_back(text("+" + std::to_string(ids.size() - 2)) | dim);
                    }
                    if (weekday_index > 0) {
                        cells.push_back(separator());
                    }
                    cells.push_back(column(vbox(std::move(lines)), width, weekday_index == 6));
                }
                weeks.push_back(hbox(std::move(cells)) | flex);
                weeks.push_back(separator());
            }
            weeks.pop_back();

            const std::string title =
                std::string{month_names[static_cast<unsigned>(selected.month()) - 1]} + " " +
                std::to_string(static_cast<int>(selected.year()));
            return vbox({text(title) | bold | center, separator(), vbox(std::move(weeks)) | flex,
                         separator(), day_panel(model)});
        }
    }

    Element render_calendar(const Model& model, int width) {
        return model.mode() == Mode::week ? render_week(model, width) : render_month(model, width);
    }
}