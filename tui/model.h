#pragma once

#include "keymap.h"

#include <taskmgr/categories.h>
#include <taskmgr/datetime.h>
#include <taskmgr/storage.h>
#include <taskmgr/task.h>
#include <taskmgr/tree.h>
#include <taskmgr/view.h>

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace taskmgr::tui {
    enum class Mode : std::uint8_t {
        list,
        week,
        month,
    };

    std::string format_day(std::chrono::sys_days day);

    struct Tab {
        std::string title;
        ViewFilter filter;
    };

    enum class Request : std::uint8_t {
        none,
        quit,
        help,
        search,
        new_sibling,
        new_child,
        rename,
        due,
        categories,
        confirm_remove,
    };

    struct TaskForm {
        std::string title;
        std::string due;
        std::string categories;
    };

    class Model {
    private:
        Storage& db_;
        std::function<TimePoint()> clock_;

        TaskTree tree_;
        CategoryList categories_;
        TimePoint now_{};

        std::vector<Tab> tabs_;
        std::size_t tab_ = 0;
        std::unordered_set<TaskId> collapsed_;
        std::unordered_set<TaskId> pinned_;
        std::string search_;
        std::vector<ViewRow> rows_;

        std::size_t cursor_ = 0;
        std::optional<TaskId> cursor_id_;

        Mode mode_ = Mode::list;
        std::chrono::sys_days day_{};
        std::map<std::chrono::sys_days, std::vector<TaskId>> by_day_;

        std::optional<TaskId> pending_remove_;

        std::string status_;
        bool status_error_ = false;

        void rebuild_tabs();
        void rebuild_rows();
        void rebuild_calendar();

        void move_cursor(std::ptrdiff_t delta);
        void place_cursor(std::size_t index);
        bool select_task(TaskId id);

        void switch_tab(std::size_t index);
        void toggle();
        Request request_remove();
        void remove(TaskId id);
        void enter_calendar(Mode mode);
        void open_day();

        void info(std::string text);
        void error(std::string text);

        std::optional<TaskId> parent_for_new(bool child) const;
        std::string names_of(CategoryMask mask) const;

    public:
        explicit Model(Storage& db, std::function<TimePoint()> clock = taskmgr::now);

        void reload();

        Request apply(const Command& command);

        TaskForm new_task_form(bool child) const;
        std::optional<std::string> submit_new(const TaskForm& form, bool child);

        std::string rename_value() const;
        std::optional<std::string> submit_rename(std::string_view title);

        std::string due_value() const;
        std::optional<std::string> submit_due(std::string_view due);

        std::string categories_value() const;
        std::optional<std::string> submit_categories(std::string_view text);

        std::size_t pending_remove_subtasks() const;
        void confirm_remove(bool yes);

        void set_search(std::string text);
        const std::string& search() const noexcept { return search_; }

        const TaskTree& tree() const noexcept { return tree_; }
        const CategoryList& categories() const noexcept { return categories_; }
        TimePoint now() const noexcept { return now_; }

        const std::vector<Tab>& tabs() const noexcept { return tabs_; }
        std::size_t tab_index() const noexcept { return tab_; }

        const std::vector<ViewRow>& rows() const noexcept { return rows_; }
        std::size_t cursor() const noexcept { return cursor_; }
        const Task* current() const;
        bool collapsed(TaskId id) const { return collapsed_.contains(id); }

        Mode mode() const noexcept { return mode_; }
        std::chrono::sys_days day() const noexcept { return day_; }
        std::chrono::sys_days today() const;
        const std::vector<TaskId>& tasks_on(std::chrono::sys_days day) const;

        const std::string& status() const noexcept { return status_; }
        bool status_is_error() const noexcept { return status_error_; }
    };
}