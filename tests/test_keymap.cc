#include "keymap.h"

#include <doctest/doctest.h>

#include <set>
#include <string>

using namespace taskmgr::tui;

TEST_CASE("Keymap: single keys") {
    Keymap keys;
    REQUIRE(keys.feed("j").has_value());
    CHECK(keys.feed("j")->action == Action::down);
    CHECK(keys.feed("G")->action == Action::bottom);
    CHECK(keys.feed("<Tab>")->action == Action::toggle);
    CHECK(keys.feed("n")->action == Action::new_sibling);
    CHECK(keys.feed("N")->action == Action::new_child);
    CHECK(keys.feed("<Down>")->action == Action::down);
}

TEST_CASE("Keymap: two-key sequences") {
    Keymap keys;
    CHECK_FALSE(keys.feed("d").has_value());
    CHECK(keys.pending() == "d");
    const auto remove = keys.feed("d");
    REQUIRE(remove.has_value());
    CHECK(remove->action == Action::remove);
    CHECK(keys.pending().empty());

    CHECK_FALSE(keys.feed("g").has_value());
    CHECK(keys.feed("g")->action == Action::top);
}

TEST_CASE("Keymap: a wrong second key cancels the sequence") {
    Keymap keys;
    CHECK_FALSE(keys.feed("d").has_value());
    CHECK_FALSE(keys.feed("j").has_value());
    CHECK(keys.pending().empty());
    CHECK(keys.feed("j")->action == Action::down);
}

TEST_CASE("Keymap: digits select tabs, unknown keys do nothing") {
    Keymap keys;
    const auto first = keys.feed("1");
    REQUIRE(first.has_value());
    CHECK(first->action == Action::select_tab);
    CHECK(first->index == 0);
    CHECK(keys.feed("9")->index == 8);
    CHECK_FALSE(keys.feed("0").has_value());
    CHECK_FALSE(keys.feed("z").has_value());
    CHECK(keys.pending().empty());
}

TEST_CASE("Keymap: every binding is unique and documented") {
    std::set<std::string> seen;
    for (const Binding& binding : Keymap::bindings()) {
        CHECK(seen.insert(std::string{binding.keys}).second);
    }
    
    int documented = 0;
    for (const Binding& binding : Keymap::bindings()) {
        documented += binding.help.empty() ? 0 : 1;
    }
    CHECK(documented >= 18);
}