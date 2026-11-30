#include <taskmgr/datetime.h>
#include <taskmgr/error.h>
#include <taskmgr/storage.h>

#include <doctest/doctest.h>
#include <sqlite3.h>
#include <unistd.h>

#include <filesystem>
#include <string>

namespace fs = std::filesystem;
using namespace taskmgr;

namespace {
    class TempDir {
    private:
        fs::path path_;
    public:
        TempDir() : path_(fs::temp_directory_path() / ("taskmgr-test-" + std::to_string(getpid()))) {
            fs::remove_all(path_);
        }
        ~TempDir() {
            std::error_code ec;
            fs::remove_all(path_, ec);
        }
        TempDir(const TempDir&) = delete;
        TempDir& operator=(const TempDir&) = delete;

        const fs::path& path() const { return path_; }
    };
}

TEST_CASE("Storage: fresh database has the latest schema") {
    Storage db = Storage::open_in_memory();
    CHECK(db.schema_version() == 1);
    CHECK(db.all().empty());
    CHECK(db.categories().empty());
}

TEST_CASE("Storage: add and get a task") {
    Storage db = Storage::open_in_memory();
    const Category study = db.add_category("study");
    const auto due = parse_due("03.12.26 18:00");
    REQUIRE(due.has_value());

    const TaskId id = db.add({.title = "  contest c++  ", .categories = study.mask(), .due = due});
    const auto task = db.get(id);
    REQUIRE(task.has_value());
    CHECK(task->id == id);
    CHECK(task->title == "contest c++");
    CHECK(task->categories == study.mask());
    CHECK(task->due == due);
    CHECK_FALSE(task->done);
    CHECK_FALSE(task->parent_id.has_value());
    CHECK_FALSE(task->is_milestone());

    CHECK_FALSE(db.get(id + 100).has_value());
}

TEST_CASE("Storage: milestone is a task without due") {
    Storage db = Storage::open_in_memory();
    const TaskId id = db.add({.title = "lucky subscription"});
    REQUIRE(db.get(id).has_value());
    CHECK(db.get(id)->is_milestone());
    CHECK(db.get(id)->categories == CategoryMask{0});
}

TEST_CASE("Storage: title validation") {
    Storage db = Storage::open_in_memory();
    CHECK_THROWS_AS(db.add({.title = ""}), Error);
    CHECK_THROWS_AS(db.add({.title = "   "}), Error);
    CHECK_THROWS_AS(db.add({.title = "two\nlines"}), Error);

    const TaskId id = db.add({.title = "ok"});
    CHECK_THROWS_AS(db.rename(id, " "), Error);
    db.rename(id, " renamed ");
    CHECK(db.get(id)->title == "renamed");
}

TEST_CASE("Storage: unknown categories are rejected") {
    Storage db = Storage::open_in_memory();
    CHECK_THROWS_AS(db.add({.title = "x", .categories = CategoryMask{1} << 3}), Error);

    const Category c = db.add_category("dev");
    const TaskId id = db.add({.title = "x", .categories = c.mask()});
    CHECK_THROWS_AS(db.set_categories(id, CategoryMask{1} << 7), Error);
    db.set_categories(id, 0);
    CHECK(db.get(id)->categories == CategoryMask{0});
}

TEST_CASE("Storage: subtasks inherit categories unless given explicitly") {
    Storage db = Storage::open_in_memory();
    const Category dev = db.add_category("dev");
    const Category study = db.add_category("study");

    const TaskId parent = db.add({.title = "very important code", .categories = dev.mask()});
    const TaskId inherited = db.add({.title = "frontend", .parent_id = parent});
    const TaskId explicit_ =
        db.add({.title = "foo()", .parent_id = parent, .categories = study.mask()});

    CHECK(db.get(inherited)->categories == dev.mask());
    CHECK(db.get(explicit_)->categories == study.mask());
    CHECK(db.get(inherited)->parent_id == parent);
}

TEST_CASE("Storage: parent must exist") {
    Storage db = Storage::open_in_memory();
    CHECK_THROWS_AS(db.add({.title = "orphan", .parent_id = 42}), Error);
}

TEST_CASE("Storage: positions grow among siblings") {
    Storage db = Storage::open_in_memory();
    const TaskId a = db.add({.title = "a"});
    const TaskId b = db.add({.title = "b"});
    const TaskId a1 = db.add({.title = "a1", .parent_id = a});
    const TaskId a2 = db.add({.title = "a2", .parent_id = a});

    CHECK(db.get(a)->position == 0);
    CHECK(db.get(b)->position == 1);
    CHECK(db.get(a1)->position == 0);
    CHECK(db.get(a2)->position == 1);
}

TEST_CASE("Storage: done is only for leaves") {
    Storage db = Storage::open_in_memory();
    const TaskId group = db.add({.title = "group"});
    db.set_done(group, true);
    CHECK(db.get(group)->done);

    const TaskId leaf = db.add({.title = "leaf", .parent_id = group});
    CHECK_FALSE(db.get(group)->done);
    CHECK_THROWS_AS(db.set_done(group, true), Error);

    db.set_done(leaf, true);
    CHECK(db.get(leaf)->done);
    db.set_done(leaf, false);
    CHECK_FALSE(db.get(leaf)->done);
}

TEST_CASE("Storage: updates on missing tasks fail") {
    Storage db = Storage::open_in_memory();
    CHECK_THROWS_AS(db.rename(7, "x"), Error);
    CHECK_THROWS_AS(db.set_due(7, std::nullopt), Error);
    CHECK_THROWS_AS(db.set_categories(7, 0), Error);
    CHECK_THROWS_AS(db.set_done(7, true), Error);
    CHECK_THROWS_AS(db.remove(7), Error);
}

TEST_CASE("Storage: set_due turns a milestone into a task and back") {
    Storage db = Storage::open_in_memory();
    const TaskId id = db.add({.title = "goal"});
    const auto due = parse_due("01.01.27");
    REQUIRE(due.has_value());

    db.set_due(id, due);
    CHECK_FALSE(db.get(id)->is_milestone());
    CHECK(db.get(id)->due == due);

    db.set_due(id, std::nullopt);
    CHECK(db.get(id)->is_milestone());
}

TEST_CASE("Storage: removing a task removes its subtree") {
    Storage db = Storage::open_in_memory();
    const TaskId root = db.add({.title = "root"});
    const TaskId child = db.add({.title = "child", .parent_id = root});
    db.add({.title = "grandchild", .parent_id = child});
    const TaskId other = db.add({.title = "other"});

    db.remove(root);
    const auto rest = db.all();
    REQUIRE(rest.size() == 1);
    CHECK(rest.front().id == other);
}

TEST_CASE("Storage: file database persists and is shared between connections") {
    const TempDir dir;
    const fs::path file = dir.path() / "nested" / "tasks.db";

    TaskId id = 0;
    {
        Storage db = Storage::open(file);
        db.add_category("study");
        id = db.add({.title = "persisted"});
    }
    CHECK(fs::exists(file));

    Storage first = Storage::open(file);
    Storage second = Storage::open(file);
    REQUIRE(first.get(id).has_value());
    CHECK(first.get(id)->title == "persisted");
    CHECK(first.categories().find("study") != nullptr);

    second.set_done(id, true);
    CHECK(first.get(id)->done);
}

TEST_CASE("Storage: reopening does not re-run migrations") {
    const TempDir dir;
    const fs::path file = dir.path() / "tasks.db";
    {
        Storage db = Storage::open(file);
        db.add({.title = "keep me"});
    }
    Storage db = Storage::open(file);
    CHECK(db.schema_version() == 1);
    CHECK(db.all().size() == 1);
}

TEST_CASE("Storage: refuses a database from a newer taskmgr") {
    const TempDir dir;
    const fs::path file = dir.path() / "tasks.db";
    { Storage db = Storage::open(file); }
    sqlite3* raw = nullptr;
    REQUIRE(sqlite3_open(file.c_str(), &raw) == SQLITE_OK);
    REQUIRE(sqlite3_exec(raw, "PRAGMA user_version = 99", nullptr, nullptr, nullptr) == SQLITE_OK);
    sqlite3_close(raw);

    CHECK_THROWS_AS(Storage::open(file), Error);
}
