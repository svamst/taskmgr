#include "model.h"
#include "snapshot.h"

#include <taskmgr/datetime.h>
#include <taskmgr/storage.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace taskmgr;
using namespace taskmgr::tui;

namespace {
    class Fixture {
    public:
        Storage db = Storage::open_in_memory();
        TimePoint now = *parse_due("01.12.26 12:00");
        Model model{db, [this] { return now; }};

        CategoryMask study = 0;
        CategoryMask dev = 0;
        TaskId goal = 0, front = 0, foo = 0, contest = 0, lab = 0;

        Fixture() {
            study = db.add_category("study").mask();
            dev = db.add_category("dev").mask();
            goal = db.add({.title = "goal", .categories = dev});
            front = db.add({.title = "front", .parent_id = goal, .due = parse_due("05.12.26 10:00")});
            foo = db.add({.title = "foo", .parent_id = goal, .due = parse_due("02.12.26 10:00")});
            contest = db.add({.title = "contest", .categories = study, .due = parse_due("03.12.26 18:00")});
            lab = db.add({.title = "lab", .categories = study, .due = parse_due("01.12.26 10:00")});
            model.reload();
        }

        Request press(Action action, int index = 0) { return model.apply({action, index}); }

        TaskId cursor() const {
            const Task* task = model.current();
            return task == nullptr ? 0 : task->id;
        }

        std::vector<TaskId> rows() const {
            std::vector<TaskId> ids;
            for (const ViewRow& row : model.rows()) {
                ids.push_back(row.id);
            }
            return ids;
        }

        void go_to(TaskId id) {
            press(Action::top);
            for (std::size_t i = 0; i < model.rows().size() && cursor() != id; ++i) {
                press(Action::down);
            }
            REQUIRE(cursor() == id);
        }
    };
}

TEST_CASE_FIXTURE(Fixture, "tui: tabs are built from categories") {
    std::vector<std::string> titles;
    for (const Tab& tab : model.tabs()) {
        titles.push_back(tab.title);
    }
    CHECK(titles == std::vector<std::string>{"all", "study", "dev", "milestones"});
    CHECK(rows() == std::vector<TaskId>{lab, goal, front, foo, contest});
}

TEST_CASE_FIXTURE(Fixture, "tui: moving the cursor") {
    CHECK(cursor() == lab);
    press(Action::down);
    CHECK(cursor() == goal);
    press(Action::bottom);
    CHECK(cursor() == contest);
    press(Action::down);
    CHECK(cursor() == contest);
    press(Action::top);
    CHECK(cursor() == lab);
    press(Action::up);
    CHECK(cursor() == lab);
}

TEST_CASE_FIXTURE(Fixture, "tui: switching tabs") {
    press(Action::right);
    CHECK(model.tabs()[model.tab_index()].title == "study");
    CHECK(rows() == std::vector<TaskId>{lab, contest});

    press(Action::left);
    press(Action::left);
    CHECK(model.tabs()[model.tab_index()].title == "milestones");
    CHECK(rows() == std::vector<TaskId>{goal, front, foo});

    press(Action::select_tab, 2);
    CHECK(model.tabs()[model.tab_index()].title == "dev");
    press(Action::select_tab, 8);
    CHECK(model.tabs()[model.tab_index()].title == "dev");
}

TEST_CASE_FIXTURE(Fixture, "tui: Tab marks a task and keeps it visible") {
    press(Action::toggle);
    CHECK(db.get(lab)->done);
    CHECK(cursor() == lab);
    CHECK(rows().front() == lab);
    CHECK(model.status() == "done: #5 lab");

    press(Action::toggle);
    CHECK_FALSE(db.get(lab)->done);

    press(Action::toggle);
    press(Action::right);
    press(Action::left);
    CHECK(rows() == std::vector<TaskId>{goal, front, foo, contest});
}

TEST_CASE_FIXTURE(Fixture, "tui: Tab folds a group and reports a completed group") {
    go_to(goal);
    press(Action::toggle);
    CHECK(model.collapsed(goal));
    CHECK(rows() == std::vector<TaskId>{lab, goal, contest});
    press(Action::toggle);
    CHECK(rows() == std::vector<TaskId>{lab, goal, front, foo, contest});

    go_to(front);
    press(Action::toggle);
    go_to(foo);
    press(Action::toggle);
    CHECK(model.status() == "done: #3 foo — group completed: goal");
}

TEST_CASE_FIXTURE(Fixture, "tui: the cursor survives changes made elsewhere") {
    go_to(contest);
    db.add({.title = "earlier", .due = parse_due("01.12.26 08:00")});
    model.reload();
    CHECK(cursor() == contest);
    CHECK(rows().front() != lab);
}

TEST_CASE_FIXTURE(Fixture, "tui: dd deletes a task, a group only after confirmation") {
    CHECK(press(Action::remove) == Request::none);
    CHECK_FALSE(db.get(lab).has_value());
    CHECK(cursor() == goal);

    CHECK(press(Action::remove) == Request::confirm_remove);
    CHECK(model.pending_remove_subtasks() == 2);
    model.confirm_remove(false);
    CHECK(db.get(goal).has_value());

    press(Action::remove);
    model.confirm_remove(true);
    CHECK_FALSE(db.get(goal).has_value());
    CHECK_FALSE(db.get(front).has_value());
    CHECK(model.status() == "deleted #1 goal (+2 subtasks)");
}

TEST_CASE_FIXTURE(Fixture, "tui: new task forms are prefilled with categories") {
    go_to(front);
    CHECK(model.new_task_form(false).categories == "dev");
    go_to(contest);
    CHECK(model.new_task_form(true).categories == "study");
    CHECK(model.new_task_form(false).categories.empty());

    press(Action::right);
    CHECK(model.new_task_form(false).categories == "study");
}

TEST_CASE_FIXTURE(Fixture, "tui: n adds next to the selected task, N inside it") {
    go_to(front);
    CHECK(model.submit_new({"back", "06.12.26", "dev"}, false) == std::nullopt);
    const Task* added = model.current();
    REQUIRE(added != nullptr);
    CHECK(added->title == "back");
    CHECK(added->parent_id == goal);
    CHECK(format_due(*added->due) == "06.12.26 23:59");

    go_to(contest);
    CHECK(model.submit_new({"report", "", ""}, true) == std::nullopt);
    REQUIRE(model.current() != nullptr);
    CHECK(model.current()->parent_id == contest);
    CHECK(model.current()->is_milestone());
}

TEST_CASE_FIXTURE(Fixture, "tui: new task validation keeps the dialog open") {
    CHECK(model.submit_new({"  ", "", ""}, false) == "title must not be empty");
    CHECK(model.submit_new({"x", "31.02.26", ""}, false).has_value());
    CHECK(model.submit_new({"x", "", "nope"}, false) ==
          "unknown category; available: study dev");
    CHECK(db.all().size() == 5);
}

TEST_CASE_FIXTURE(Fixture, "tui: rename, deadline and categories dialogs") {
    go_to(contest);
    CHECK(model.rename_value() == "contest");
    CHECK(model.due_value() == "03.12.26 18:00");
    CHECK(model.categories_value() == "study");

    CHECK(model.submit_rename("contest c++") == std::nullopt);
    CHECK(db.get(contest)->title == "contest c++");

    CHECK(model.submit_due("bad").has_value());
    CHECK(model.submit_due("") == std::nullopt);
    CHECK(db.get(contest)->is_milestone());

    CHECK(model.submit_categories("study dev") == std::nullopt);
    CHECK(db.get(contest)->categories == (study | dev));
    CHECK(model.submit_categories("nope").has_value());
}

TEST_CASE_FIXTURE(Fixture, "tui: dialogs need a selected task") {
    CHECK(press(Action::rename) == Request::rename);
    CHECK(press(Action::search) == Request::search);
    CHECK(press(Action::help) == Request::help);
    CHECK(press(Action::quit) == Request::quit);

    model.set_search("no such task");
    CHECK(model.rows().empty());
    CHECK(press(Action::rename) == Request::none);
    CHECK(model.status_is_error());
}

TEST_CASE_FIXTURE(Fixture, "tui: search filters the list, Esc clears it") {
    model.set_search("CONT");
    CHECK(rows() == std::vector<TaskId>{contest});
    press(Action::back);
    CHECK(model.search().empty());
    CHECK(rows().size() == 5);
}

TEST_CASE_FIXTURE(Fixture, "tui: calendar opens on the selected task's day") {
    go_to(contest);
    press(Action::week);
    CHECK(model.mode() == Mode::week);
    CHECK(format_day(model.day()) == "03.12.26");
    CHECK(model.tasks_on(model.day()) == std::vector<TaskId>{contest});

    press(Action::right);
    CHECK(format_day(model.day()) == "04.12.26");
    press(Action::up);
    CHECK(format_day(model.day()) == "27.11.26");
    CHECK(press(Action::rename) == Request::none);

    press(Action::down);
    press(Action::left);
    press(Action::left);
    press(Action::open);
    CHECK(model.mode() == Mode::list);
    CHECK(cursor() == foo);

    press(Action::month);
    press(Action::back);
    CHECK(model.mode() == Mode::list);
}

TEST_CASE_FIXTURE(Fixture, "tui: the screen shows tasks and tabs") {
    const std::string list = snapshot(model, 80, 12);
    CHECK(list.find("1:all") != std::string::npos);
    CHECK(list.find("contest") != std::string::npos);
    CHECK(list.find("01.12.26 10:00") != std::string::npos);

    press(Action::month);
    const std::string month = snapshot(model, 80, 30);
    CHECK(month.find("December 2026") != std::string::npos);
    CHECK(month.find("lab") != std::string::npos);
}