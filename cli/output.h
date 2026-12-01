#pragma once

#include "context.h"

#include <taskmgr/categories.h>
#include <taskmgr/task.h>
#include <taskmgr/tree.h>

#include <iosfwd>
#include <optional>
#include <string_view>

namespace taskmgr::cli {
    struct Style {
        std::string_view reset;
        std::string_view bold;
        std::string_view dim;
        std::string_view red;
        std::string_view yellow;
        std::string_view cyan;
    };

    const Style& style(bool color);

    bool color_wanted();

    enum class DueState {
        upcoming,
        today,
        overdue,
    };
    DueState due_state(TimePoint due, TimePoint now);

    struct TaskView {
        const Task* task = nullptr;

        std::optional<Progress> progress{};

        std::optional<TimePoint> next_due{};

        int depth = 0;
        bool context = false;
    };

    void write_task(std::ostream& out, const Style& s, TimePoint now, const TaskView& view,
                    const CategoryList& categories, int id_width = 0);

    int id_width(TaskId id);
}
