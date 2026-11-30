#include <taskmgr/categories.h>
#include <taskmgr/error.h>
#include <taskmgr/storage.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace taskmgr;

TEST_CASE("category_name_error: valid names") {
    CHECK_FALSE(category_name_error("study").has_value());
    CHECK_FALSE(category_name_error("dev").has_value());
    CHECK_FALSE(category_name_error("side-projects").has_value());
    CHECK_FALSE(category_name_error("cpp20").has_value());
}

TEST_CASE("category_name_error: invalid names") {
    CHECK(category_name_error("").has_value());
    CHECK(category_name_error("x").has_value());
    CHECK(category_name_error("Study").has_value());
    CHECK(category_name_error("учёба").has_value());
    CHECK(category_name_error("2do").has_value());
    CHECK(category_name_error("-dev").has_value());
    CHECK(category_name_error("dev-").has_value());
    CHECK(category_name_error("my_dev").has_value());
    CHECK(category_name_error("my dev").has_value());
    CHECK(category_name_error(std::string(33, 'a')).has_value());
}

TEST_CASE("category_name_error: reserved names") {
    for (const auto name : reserved_category_names()) {
        CHECK(is_reserved_category_name(name));
        CHECK(category_name_error(name).has_value());
    }
    CHECK(is_reserved_category_name("milestone"));
    CHECK(is_reserved_category_name("due"));
    CHECK_FALSE(is_reserved_category_name("study"));
}

TEST_CASE("Storage: categories get the lowest free bit") {
    Storage db = Storage::open_in_memory();
    CHECK(db.add_category("study").bit == 0);
    CHECK(db.add_category("work").bit == 1);
    CHECK(db.add_category("dev").bit == 2);

    db.remove_category("work");
    CHECK(db.add_category("projects").bit == 1);

    const CategoryList list = db.categories();
    REQUIRE(list.size() == 3);
    REQUIRE(list.find("projects") != nullptr);
    CHECK(list.find("projects")->bit == 1);
    CHECK(list.find("work") == nullptr);
}

TEST_CASE("Storage: category validation and duplicates") {
    Storage db = Storage::open_in_memory();
    db.add_category("study");
    CHECK_THROWS_AS(db.add_category("study"), Error);
    CHECK_THROWS_AS(db.add_category("milestone"), Error);
    CHECK_THROWS_AS(db.add_category("Bad Name"), Error);
    CHECK_THROWS_AS(db.remove_category("nope"), Error);
}

TEST_CASE("Storage: removing a category clears its bit from tasks") {
    Storage db = Storage::open_in_memory();
    const Category study = db.add_category("study");
    const Category dev = db.add_category("dev");

    const TaskId id = db.add({.title = "contest", .categories = study.mask() | dev.mask()});
    db.remove_category("study");

    const auto task = db.get(id);
    REQUIRE(task.has_value());
    CHECK(task->categories == dev.mask());

    const Category fresh = db.add_category("fresh");
    CHECK(fresh.bit == study.bit);
    CHECK((db.get(id)->categories & fresh.mask()) == CategoryMask{0});
}

TEST_CASE("Storage: renaming a category keeps its tasks") {
    Storage db = Storage::open_in_memory();
    const Category c = db.add_category("uni");
    const TaskId id = db.add({.title = "lab", .categories = c.mask()});

    db.rename_category("uni", "study");
    const CategoryList list = db.categories();
    REQUIRE(list.find("study") != nullptr);
    CHECK(list.find("study")->bit == c.bit);
    CHECK(list.find("uni") == nullptr);
    CHECK(db.get(id)->categories == c.mask());

    CHECK_THROWS_AS(db.rename_category("nope", "other"), Error);
    db.add_category("dev");
    CHECK_THROWS_AS(db.rename_category("study", "dev"), Error);
}

TEST_CASE("CategoryList: names and masks") {
    const CategoryList list{{{2, "dev"}, {0, "study"}, {5, "projects"}}};
    const auto mask = (CategoryMask{1} << 0) | (CategoryMask{1} << 5);

    CHECK(list.known_mask() == (mask | (CategoryMask{1} << 2)));
    CHECK(list.names_of(mask) == std::vector<std::string>{"study", "projects"});
    CHECK(list.names_of(0).empty());

    const std::vector<std::string> names{"projects", "study"};
    CHECK(list.mask_of(names) == mask);

    const std::vector<std::string> unknown{"study", "nope"};
    CHECK_THROWS_AS(list.mask_of(unknown), Error);
}
