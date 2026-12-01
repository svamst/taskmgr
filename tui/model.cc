#include "model.h"

#include <taskmgr/error.h>

#include <algorithm>
#include <string>
#include <utility>

namespace taskmgr::tui {
    namespace {
        using std::chrono::days;
        using std::chrono::sys_days;

        std::string_view trim(std::string_view text) {
            constexpr std::string_view spaces = " \t\r\n";
            const auto first = text.find_first_not_of(spaces);
            if (first == std::string_view::npos) {
                return {};
            }
            return text.substr(first, text.find_last_not_of(spaces) - first + 1);
        }

        std::string task_ref(const Task& task) {
            return "#" + std::to_string(task.id) + " " + task.title;
        }

        std::optional<std::optional<TimePoint>> parse_due_field(std::string_view text) {
            text = trim(text);
            if (text.empty()) {
                return std::optional<TimePoint>{};
            }
            if (const auto due = parse_due(text)) {
                return std::optional<std::optional<TimePoint>>{std::in_place, due};
            }
            return std::nullopt;
        }

        constexpr std::string_view due_format_error =
            "deadline: expected dd.mm.yy or dd.mm.yy HH:MM (empty: milestone)";
    }

    std::string format_day(sys_days day) {
        const std::chrono::year_month_day date{day};
        const auto two = [](unsigned value) {
            return std::string{static_cast<char>('0' + value / 10 % 10),
                               static_cast<char>('0' + value % 10)};
        };
        return two(static_cast<unsigned>(date.day())) + "." +
               two(static_cast<unsigned>(date.month())) + "." +
               two(static_cast<unsigned>(static_cast<int>(date.year()) % 100));
    }

    Model::Model(Storage& db, std::function<TimePoint()> clock)
        : db_(db), clock_(std::move(clock)) {}

    void Model::reload() {
        categories_ = db_.categories();
        tree_ = TaskTree{db_.all()};
        now_ = clock_();
        if (day_ == sys_days{}) {
            day_ = today();
        }
        rebuild_tabs();
        rebuild_rows();
        rebuild_calendar();
    }

    void Model::rebuild_tabs() {
        const std::string active = tabs_.empty() ? std::string{} : tabs_[tab_].title;

        tabs_.clear();
        tabs_.push_back({"all", {}});
        for (const Category& category : categories_) {
            ViewFilter filter;
            filter.categories = category.mask();
            tabs_.push_back({category.name, filter});
        }
        ViewFilter milestones;
        milestones.milestones_only = true;
        tabs_.push_back({"milestones", milestones});

        tab_ = 0;
        for (std::size_t i = 0; i < tabs_.size(); ++i) {
            if (tabs_[i].title == active) {
                tab_ = i;
            }
        }
    }

    void Model::rebuild_rows() {
        ViewFilter filter = tabs_[tab_].filter;
        filter.text = search_;
        filter.pinned = &pinned_;
        rows_ = visible_rows(tree_, filter, collapsed_);

        if (cursor_id_) {
            const auto it = std::find_if(rows_.begin(), rows_.end(),
                                         [this](const ViewRow& row) { return row.id == *cursor_id_; });
            if (it != rows_.end()) {
                cursor_ = static_cast<std::size_t>(it - rows_.begin());
            }
        }
        place_cursor(cursor_);
    }

    void Model::rebuild_calendar() {
        by_day_.clear();
        const CategoryMask categories = tabs_[tab_].filter.categories;

        std::vector<TaskId> stack = tree_.roots();
        while (!stack.empty()) {
            const TaskId id = stack.back();
            stack.pop_back();
            const auto& children = tree_.children(id);
            stack.insert(stack.end(), children.begin(), children.end());

            const Task& task = *tree_.find(id);
            if (!task.due || tree_.is_done(id)) {
                continue;
            }
            if (categories != 0 && (task.categories & categories) == 0) {
                continue;
            }
            by_day_[sys_days{local_date(*task.due)}].push_back(id);
        }

        for (auto& [day, ids] : by_day_) {
            std::sort(ids.begin(), ids.end(), [this](TaskId a, TaskId b) {
                return *tree_.find(a)->due < *tree_.find(b)->due;
            });
        }
    }

    void Model::place_cursor(std::size_t index) {
        if (rows_.empty()) {
            cursor_ = 0;
            cursor_id_.reset();
            return;
        }
        cursor_ = std::min(index, rows_.size() - 1);
        cursor_id_ = rows_[cursor_].id;
    }

    void Model::move_cursor(std::ptrdiff_t delta) {
        if (rows_.empty()) {
            return;
        }
        const auto last = static_cast<std::ptrdiff_t>(rows_.size()) - 1;
        const auto target = std::clamp(static_cast<std::ptrdiff_t>(cursor_) + delta,
                                       std::ptrdiff_t{0}, last);
        place_cursor(static_cast<std::size_t>(target));
    }

    bool Model::select_task(TaskId id) {
        for (std::size_t i = 0; i < rows_.size(); ++i) {
            if (rows_[i].id == id) {
                place_cursor(i);
                return true;
            }
        }
        return false;
    }

    const Task* Model::current() const {
        if (rows_.empty()) {
            return nullptr;
        }
        return tree_.find(rows_[cursor_].id);
    }

    Request Model::apply(const Command& command) {
        status_.clear();
        status_error_ = false;

        const bool calendar = mode_ != Mode::list;
        switch (command.action) {
        case Action::down:
            if (calendar) {
                day_ += days{7};
            } else {
                move_cursor(1);
            }
            break;
        case Action::up:
            if (calendar) {
                day_ -= days{7};
            } else {
                move_cursor(-1);
            }
            break;
        case Action::top:
            if (!calendar) {
                place_cursor(0);
            }
            break;
        case Action::bottom:
            if (!calendar && !rows_.empty()) {
                place_cursor(rows_.size() - 1);
            }
            break;
        case Action::left:
            if (calendar) {
                day_ -= days{1};
            } else {
                switch_tab((tab_ + tabs_.size() - 1) % tabs_.size());
            }
            break;
        case Action::right:
            if (calendar) {
                day_ += days{1};
            } else {
                switch_tab((tab_ + 1) % tabs_.size());
            }
            break;
        case Action::select_tab:
            if (!calendar && command.index >= 0 &&
                static_cast<std::size_t>(command.index) < tabs_.size()) {
                switch_tab(static_cast<std::size_t>(command.index));
            }
            break;
        case Action::toggle:
            if (!calendar) {
                toggle();
            }
            break;
        case Action::new_sibling:
            return calendar ? Request::none : Request::new_sibling;
        case Action::new_child:
        case Action::rename:
        case Action::due:
        case Action::categories:
            if (calendar) {
                return Request::none;
            }
            if (current() == nullptr) {
                error("no task selected");
                return Request::none;
            }
            switch (command.action) {
            case Action::new_child:
                return Request::new_child;
            case Action::rename:
                return Request::rename;
            case Action::due:
                return Request::due;
            default:
                return Request::categories;
            }
        case Action::remove:
            return calendar ? Request::none : request_remove();
        case Action::week:
            enter_calendar(Mode::week);
            break;
        case Action::month:
            enter_calendar(Mode::month);
            break;
        case Action::open:
            if (calendar) {
                open_day();
            }
            break;
        case Action::back:
            if (calendar) {
                mode_ = Mode::list;
            } else if (!search_.empty()) {
                set_search({});
            }
            break;
        case Action::search:
            return calendar ? Request::none : Request::search;
        case Action::help:
            return Request::help;
        case Action::quit:
            return Request::quit;
        }
        return Request::none;
    }

    void Model::switch_tab(std::size_t index) {
        tab_ = index;
        pinned_.clear();
        rebuild_rows();
        rebuild_calendar();
    }

    void Model::toggle() {
        const Task* task = current();
        if (task == nullptr) {
            return;
        }
        const TaskId id = task->id;

        if (tree_.is_group(id)) {
            if (!collapsed_.erase(id)) {
                collapsed_.insert(id);
            }
            rebuild_rows();
            return;
        }

        const bool done = !task->done;
        const std::string ref = task_ref(*task);
        const std::optional<TaskId> parent = task->parent_id;
        try {
            db_.set_done(id, done);
        } catch (const Error& e) {
            error(e.what());
            return;
        }
        if (done) {
            pinned_.insert(id);
        }
        reload();

        std::string message = (done ? "done: " : "not done: ") + ref;
        if (done && parent && tree_.is_done(*parent)) {
            message += " — group completed: " + tree_.find(*parent)->title;
        }
        info(std::move(message));
    }

    Request Model::request_remove() {
        const Task* task = current();
        if (task == nullptr) {
            return Request::none;
        }
        if (tree_.descendant_count(task->id) > 0) {
            pending_remove_ = task->id;
            return Request::confirm_remove;
        }
        remove(task->id);
        return Request::none;
    }

    std::size_t Model::pending_remove_subtasks() const {
        return pending_remove_ ? tree_.descendant_count(*pending_remove_) : 0;
    }

    void Model::confirm_remove(bool yes) {
        if (yes && pending_remove_) {
            remove(*pending_remove_);
        }
        pending_remove_.reset();
    }

    void Model::remove(TaskId id) {
        const Task* task = tree_.find(id);
        if (task == nullptr) {
            return;
        }
        const std::string ref = task_ref(*task);
        const std::size_t subtasks = tree_.descendant_count(id);
        try {
            db_.remove(id);
        } catch (const Error& e) {
            error(e.what());
            return;
        }
        reload();
        info("deleted " + ref +
             (subtasks > 0 ? " (+" + std::to_string(subtasks) + " subtasks)" : std::string{}));
    }

    sys_days Model::today() const { return sys_days{local_date(now_)}; }

    const std::vector<TaskId>& Model::tasks_on(sys_days day) const {
        static const std::vector<TaskId> none;
        const auto it = by_day_.find(day);
        return it == by_day_.end() ? none : it->second;
    }

    void Model::enter_calendar(Mode mode) {
        if (mode_ == Mode::list) {
            const Task* task = current();
            day_ = (task != nullptr && task->due) ? sys_days{local_date(*task->due)} : today();
        }
        mode_ = mode;
    }

    void Model::open_day() {
        mode_ = Mode::list;
        for (const TaskId id : tasks_on(day_)) {
            if (select_task(id)) {
                return;
            }
        }
        info("no visible tasks on " + format_day(day_));
    }

    std::string Model::names_of(CategoryMask mask) const {
        std::string result;
        for (const std::string& name : categories_.names_of(mask)) {
            if (!result.empty()) {
                result += ' ';
            }
            result += name;
        }
        return result;
    }

    std::optional<TaskId> Model::parent_for_new(bool child) const {
        const Task* task = current();
        if (task == nullptr) {
            return std::nullopt;
        }
        return child ? std::optional<TaskId>{task->id} : task->parent_id;
    }

    TaskForm Model::new_task_form(bool child) const {
        TaskForm form;
        if (const auto parent = parent_for_new(child)) {
            form.categories = names_of(tree_.find(*parent)->categories);
        } else {
            form.categories = names_of(tabs_[tab_].filter.categories);
        }
        return form;
    }

    std::optional<std::string> Model::submit_new(const TaskForm& form, bool child) {
        const std::string_view title = trim(form.title);
        if (title.empty()) {
            return "title must not be empty";
        }
        const auto due = parse_due_field(form.due);
        if (!due) {
            return std::string{due_format_error};
        }
        const auto categories = categories_.parse(form.categories);
        if (!categories) {
            return "unknown category; available: " + names_of(categories_.known_mask());
        }

        NewTask task;
        task.title = std::string{title};
        task.parent_id = parent_for_new(child);
        task.categories = categories;
        task.due = *due;

        TaskId id = 0;
        try {
            id = db_.add(task);
        } catch (const Error& e) {
            return std::string{e.what()};
        }

        if (task.parent_id) {
            collapsed_.erase(*task.parent_id);
        }
        reload();
        const bool visible = select_task(id);
        info("added #" + std::to_string(id) + (visible ? "" : " (hidden by this tab or search)"));
        return std::nullopt;
    }

    std::string Model::rename_value() const {
        const Task* task = current();
        return task == nullptr ? std::string{} : task->title;
    }

    std::optional<std::string> Model::submit_rename(std::string_view title) {
        const Task* task = current();
        if (task == nullptr) {
            return "no task selected";
        }
        if (trim(title).empty()) {
            return "title must not be empty";
        }
        try {
            db_.rename(task->id, title);
        } catch (const Error& e) {
            return std::string{e.what()};
        }
        reload();
        return std::nullopt;
    }

    std::string Model::due_value() const {
        const Task* task = current();
        return task == nullptr || !task->due ? std::string{} : format_due(*task->due);
    }

    std::optional<std::string> Model::submit_due(std::string_view text) {
        const Task* task = current();
        if (task == nullptr) {
            return "no task selected";
        }
        const auto due = parse_due_field(text);
        if (!due) {
            return std::string{due_format_error};
        }
        try {
            db_.set_due(task->id, *due);
        } catch (const Error& e) {
            return std::string{e.what()};
        }
        reload();
        if (*due && **due < now_) {
            info("note: this deadline has already passed");
        }
        return std::nullopt;
    }

    std::string Model::categories_value() const {
        const Task* task = current();
        return task == nullptr ? std::string{} : names_of(task->categories);
    }

    std::optional<std::string> Model::submit_categories(std::string_view text) {
        const Task* task = current();
        if (task == nullptr) {
            return "no task selected";
        }
        const auto mask = categories_.parse(text);
        if (!mask) {
            return "unknown category; available: " + names_of(categories_.known_mask());
        }
        try {
            db_.set_categories(task->id, *mask);
        } catch (const Error& e) {
            return std::string{e.what()};
        }
        reload();
        return std::nullopt;
    }

    void Model::set_search(std::string text) {
        search_ = std::move(text);
        rebuild_rows();
    }

    void Model::info(std::string text) {
        status_ = std::move(text);
        status_error_ = false;
    }

    void Model::error(std::string text) {
        status_ = std::move(text);
        status_error_ = true;
    }
}