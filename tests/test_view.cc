#include <taskmgr/datetime.h>
#include <taskmgr/view.h>

#include <doctest/doctest.h>

#include <unordered_set>
#include <vector>

using namespace taskmgr;

namespace {
    Task make(TaskId id, std::optional<TaskId> parent, const char* title, CategoryMask cats = 0,
              const char* due = nullptr, bool done = false) {
        Task t;
        t.id = id;
        t.parent_id = parent;
        t.title = title;
        t.categories = cats;
        if (due != nullptr) {
            t.due = parse_due(due);
        }
        t.done = done;
        return t;
    }

    std::vector<TaskId> ids(const std::vector<ViewRow>& rows) {
        std::vector<TaskId> result;
        for (const ViewRow& row : rows) {
            result.push_back(row.id);
        }
        return result;
    }

    TaskTree sample() {
        return TaskTree{{make(1, std::nullopt, "Очень важный код", 2),
                         make(2, 1, "Сделать фронт", 2, "05.12.26 10:00"),
                         make(3, 1, "Реализовать foo()", 2, "02.12.26 10:00", true),
                         make(4, std::nullopt, "Контест", 1, "03.12.26 18:00"),
                         make(5, std::nullopt, "Лаба", 1, "01.12.26 10:00")}};
    }
}

TEST_CASE("visible_rows: nearest deadline first, done hidden") {
    const auto rows = visible_rows(sample(), {});
    CHECK(ids(rows) == std::vector<TaskId>{5, 4, 1, 2});
    CHECK(rows[3].depth == 1);
}

TEST_CASE("visible_rows: show_done and pinned") {
    ViewFilter all;
    all.show_done = true;
    CHECK(ids(visible_rows(sample(), all)) == std::vector<TaskId>{5, 4, 1, 2, 3});

    const std::unordered_set<TaskId> pinned{3};
    ViewFilter with_pin;
    with_pin.pinned = &pinned;
    CHECK(ids(visible_rows(sample(), with_pin)) == std::vector<TaskId>{5, 4, 1, 2, 3});
}

TEST_CASE("visible_rows: a pinned task keeps its finished group visible") {
    const TaskTree tree{{make(1, std::nullopt, "group"), make(2, 1, "leaf", 0, nullptr, true)}};
    CHECK(visible_rows(tree, {}).empty());

    const std::unordered_set<TaskId> pinned{2};
    ViewFilter filter;
    filter.pinned = &pinned;
    const auto rows = visible_rows(tree, filter);
    CHECK(ids(rows) == std::vector<TaskId>{1, 2});
    CHECK(rows[0].context);
    CHECK_FALSE(rows[1].context);
}

TEST_CASE("visible_rows: categories and milestones") {
    ViewFilter study;
    study.categories = 1;
    CHECK(ids(visible_rows(sample(), study)) == std::vector<TaskId>{5, 4});

    ViewFilter milestones;
    milestones.milestones_only = true;
    CHECK(ids(visible_rows(sample(), milestones)) == std::vector<TaskId>{1, 2});
}

TEST_CASE("visible_rows: collapsed groups hide children") {
    const std::unordered_set<TaskId> collapsed{1};
    CHECK(ids(visible_rows(sample(), {}, collapsed)) == std::vector<TaskId>{5, 4, 1});
}

TEST_CASE("visible_rows: search is case-insensitive and opens collapsed groups") {
    ViewFilter search;
    search.text = "ФРОНТ";
    const std::unordered_set<TaskId> collapsed{1};
    const auto rows = visible_rows(sample(), search, collapsed);
    CHECK(ids(rows) == std::vector<TaskId>{1, 2});
    CHECK(rows[0].context);
}

TEST_CASE("contains_ignore_case: latin and cyrillic") {
    CHECK(contains_ignore_case("Contest C++", "contest c"));
    CHECK(contains_ignore_case("Подписка на Удачу", "удачу"));
    CHECK(contains_ignore_case("Ёлка", "ёл"));
    CHECK(contains_ignore_case("anything", ""));
    CHECK_FALSE(contains_ignore_case("Лаба", "лабы"));
    CHECK_FALSE(contains_ignore_case("\xff\xfe broken", "x"));
}