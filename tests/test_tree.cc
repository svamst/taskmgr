#include <taskmgr/datetime.h>
#include <taskmgr/tree.h>

#include <doctest/doctest.h>

#include <vector>

using namespace taskmgr;

namespace {
    Task make(TaskId id, std::optional<TaskId> parent = std::nullopt, bool done = false,
            std::optional<TimePoint> due = std::nullopt, std::int64_t position = 0) {
        Task t;
        t.id = id;
        t.parent_id = parent;
        t.title = "task " + std::to_string(id);
        t.done = done;
        t.due = due;
        t.position = position;
        return t;
    }

    TimePoint at(const char* text) {
        const auto tp = parse_due(text);
        REQUIRE(tp.has_value());
        return *tp;
    }

    std::vector<TaskId> ids(const std::vector<TreeRow>& rows) {
        std::vector<TaskId> result;
        for (const TreeRow& row : rows) {
            result.push_back(row.id);
        }
        return result;
    }
}

TEST_CASE("TaskTree: empty") {
    const TaskTree tree;
    CHECK(tree.size() == 0);
    CHECK(tree.roots().empty());
    CHECK(tree.flatten().empty());
    CHECK(tree.find(1) == nullptr);
    CHECK(tree.children(1).empty());
}

TEST_CASE("TaskTree: leaf progress follows its done flag") {
    const TaskTree tree{{make(1), make(2, std::nullopt, true)}};
    CHECK(tree.progress(1).done == 0);
    CHECK(tree.progress(1).total == 1);
    CHECK_FALSE(tree.is_done(1));
    CHECK(tree.is_done(2));
    CHECK_FALSE(tree.is_group(1));
}

TEST_CASE("TaskTree: group is done when all leaves are done") {
    const TaskTree tree{{make(1), make(2, 1, true), make(3, 1, false), make(4, 1, true)}};
    CHECK(tree.is_group(1));
    CHECK(tree.progress(1).done == 2);
    CHECK(tree.progress(1).total == 3);
    CHECK_FALSE(tree.is_done(1));

    const TaskTree finished{{make(1), make(2, 1, true), make(3, 1, true)}};
    CHECK(finished.is_done(1));
}

TEST_CASE("TaskTree: group's own done flag is ignored") {
    const TaskTree tree{{make(1, std::nullopt, true), make(2, 1, false)}};
    CHECK_FALSE(tree.is_done(1));
}

TEST_CASE("TaskTree: progress counts leaves across three levels") {
    const TaskTree tree{{make(1), make(2, 1), make(3, 1, true), make(4, 2, true), make(5, 2)}};
    CHECK(tree.progress(1).done == 2);
    CHECK(tree.progress(1).total == 3);
    CHECK(tree.progress(2).done == 1);
    CHECK(tree.progress(2).total == 2);
    CHECK(tree.descendant_count(1) == 4);
    CHECK(tree.descendant_count(2) == 2);
    CHECK(tree.descendant_count(5) == 0);
}

TEST_CASE("TaskTree: children are ordered by position, then id") {
    const TaskTree tree{{make(10, std::nullopt, false, std::nullopt, 1),
                         make(11, std::nullopt, false, std::nullopt, 0),
                         make(12, 10, false, std::nullopt, 5), make(13, 10, false, std::nullopt, 2),
                         make(14, 10, false, std::nullopt, 2)}};
    CHECK(tree.roots() == std::vector<TaskId>{11, 10});
    CHECK(tree.children(10) == std::vector<TaskId>{13, 14, 12});
}

TEST_CASE("TaskTree: flatten walks depth-first and respects collapsed groups") {
    const TaskTree tree{{make(1), make(2, 1), make(3, 2), make(4, 1, false, std::nullopt, 1),
                         make(5, std::nullopt, false, std::nullopt, 1)}};

    const auto rows = tree.flatten();
    CHECK(ids(rows) == std::vector<TaskId>{1, 2, 3, 4, 5});
    REQUIRE(rows.size() == 5);
    CHECK(rows[0].depth == 0);
    CHECK(rows[1].depth == 1);
    CHECK(rows[2].depth == 2);
    CHECK(rows[3].depth == 1);
    CHECK(rows[4].depth == 0);

    CHECK(ids(tree.flatten({2})) == std::vector<TaskId>{1, 2, 4, 5});
    CHECK(ids(tree.flatten({1})) == std::vector<TaskId>{1, 5});
}

TEST_CASE("TaskTree: nearest_due looks at unfinished work in the subtree") {
    const TimePoint early = at("01.12.26 10:00");
    const TimePoint mid = at("05.12.26 10:00");
    const TimePoint late = at("20.12.26 10:00");

    const TaskTree tree{{make(1), make(2, 1, true, early), make(3, 1, false, late),
                         make(4, 1, false, mid), make(5)}};
    CHECK(tree.nearest_due(1) == mid);
    CHECK(tree.nearest_due(2) == std::nullopt);
    CHECK(tree.nearest_due(5) == std::nullopt);
    
    const TaskTree with_own{{make(1, std::nullopt, false, early), make(2, 1, false, late)}};
    CHECK(with_own.nearest_due(1) == early);

    const TaskTree finished{{make(1, std::nullopt, false, early), make(2, 1, true, late)}};
    CHECK(finished.nearest_due(1) == std::nullopt);
}

TEST_CASE("TaskTree: task with a missing parent becomes a root") {
    const TaskTree tree{{make(1), make(2, 99)}};
    CHECK(tree.roots() == std::vector<TaskId>{1, 2});
}
