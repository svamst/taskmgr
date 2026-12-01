#include "cli.h"
#include "context.h"

#include <taskmgr/datetime.h>
#include <taskmgr/storage.h>

#include <doctest/doctest.h>

#include <initializer_list>
#include <sstream>
#include <string>
#include <vector>

using namespace taskmgr;

namespace {
    class Cli {
    public:
        Storage db = Storage::open_in_memory();
        std::string out;
        std::string err;
        bool interactive = true;
        TimePoint now = *parse_due("01.12.26 12:00");

        int run(std::initializer_list<const char*> args, const std::string& input = "") {
            std::vector<const char*> argv{"taskmgr"};
            argv.insert(argv.end(), args.begin(), args.end());

            std::istringstream in{input};
            std::ostringstream out_stream;
            std::ostringstream err_stream;
            cli::Context ctx{
                .db = db,
                .in = in,
                .out = out_stream,
                .err = err_stream,
                .interactive = interactive,
                .color = false,
                .now = now,
            };
            const int code = cli::run(static_cast<int>(argv.size()), argv.data(), ctx);
            out = out_stream.str();
            err = err_stream.str();
            return code;
        }

        bool out_has(const std::string& text) const { return out.find(text) != std::string::npos; }
        bool err_has(const std::string& text) const { return err.find(text) != std::string::npos; }
    };
}

TEST_CASE("cli: --version and --help") {
    Cli cli;
    CHECK(cli.run({"--version"}) == 0);
    CHECK(cli.out_has("0."));

    CHECK(cli.run({"--help"}) == 0);
    CHECK(cli.out_has("add"));
    CHECK(cli.out_has("ls"));
}

TEST_CASE("cli: unknown option is a usage error with category hint") {
    Cli cli;
    cli.run({"cat", "add", "study"});
    CHECK(cli.run({"add", "x", "--stuyd", "-m"}) == 2);
    CHECK(cli.err_has("--stuyd"));
    CHECK(cli.err_has("Categories: --study"));
    CHECK(cli.db.all().empty());
}

TEST_CASE("cli: cat add, ls, rename, rm") {
    Cli cli;
    CHECK(cli.run({"cat", "add", "study", "dev"}) == 0);
    CHECK(cli.db.categories().size() == 2);

    CHECK(cli.run({"cat", "ls", "--plain"}) == 0);
    CHECK(cli.out == "study\ndev\n");

    cli.run({"add", "lab", "--study", "-m"});
    CHECK(cli.run({"cat", "ls"}) == 0);
    CHECK(cli.out_has("study  1 open"));
    CHECK(cli.out_has("dev    0 open"));

    CHECK(cli.run({"cat", "rename", "study", "uni"}) == 0);
    CHECK(cli.db.categories().find("uni") != nullptr);

    CHECK(cli.run({"cat", "rm", "uni"}) == 0);
    CHECK(cli.out_has("from 1 task"));
    CHECK(cli.db.all().front().categories == CategoryMask{0});
}

TEST_CASE("cli: cat add validates everything before adding") {
    Cli cli;
    CHECK(cli.run({"cat", "add", "good", "Bad"}) == 1);
    CHECK(cli.db.categories().empty());

    CHECK(cli.run({"cat", "add", "dev", "dev"}) == 1);
    CHECK(cli.run({"cat", "add", "due"}) == 1);
    CHECK(cli.db.categories().empty());

    CHECK(cli.run({"cat", "rm", "nope"}) == 1);
    CHECK(cli.err_has("unknown category 'nope'"));
}

TEST_CASE("cli: add with flags does not ask anything") {
    Cli cli;
    cli.interactive = false;
    cli.run({"cat", "add", "study"});

    CHECK(cli.run({"add", "contest", "c++", "--study", "-d", "03.12.26 18:00"}) == 0);
    CHECK(cli.out == "#1 [ ] contest c++  03.12.26 18:00  [study]\n");

    CHECK(cli.run({"add", "goal", "--milestone"}) == 0);
    CHECK(cli.out == "#2 [ ] goal\n");

    CHECK(cli.run({"add", "end of day", "--due", "05.12.26"}) == 0);
    CHECK(cli.out_has("05.12.26 23:59"));
}

TEST_CASE("cli: add rejects bad input without touching the database") {
    Cli cli;
    cli.interactive = false;

    CHECK(cli.run({"add", "x"}) == 1);
    CHECK(cli.err_has("--due or --milestone is required"));

    CHECK(cli.run({"add", "x", "-d", "31.02.26"}) == 1);
    CHECK(cli.err_has("invalid --due"));

    CHECK(cli.run({"add", "x", "-d", "03.12.26", "-m"}) == 2);

    CHECK(cli.run({"add", "-m"}) == 1);
    CHECK(cli.db.all().empty());
}

TEST_CASE("cli: add asks for date and time, re-asking on mistakes") {
    Cli cli;
    CHECK(cli.run({"add", "contest"}, "31.02.26\n03.12.26\n\n") == 0);
    CHECK(cli.err_has("Date (dd.mm.yy): expected dd.mm.yy"));
    CHECK(cli.out_has("03.12.26 23:59"));

    CHECK(cli.run({"add", "lab"}, "04.12.26\n25:00\n9:30\n") == 0);
    CHECK(cli.err_has("expected HH:MM"));
    CHECK(cli.out_has("04.12.26 09:30"));
}

TEST_CASE("cli: add asks everything when the title is missing") {
    Cli cli;
    cli.run({"cat", "add", "study", "dev"});

    CHECK(cli.run({"add"}, "\ncontest c++\nstudy nope\nstudy --dev\n03.12.26\n18:00\n") == 0);
    CHECK(cli.err_has("title must not be empty"));
    CHECK(cli.err_has("unknown category"));
    CHECK(cli.out == "#1 [ ] contest c++  03.12.26 18:00  [study dev]\n");
}

TEST_CASE("cli: Ctrl+D cancels add") {
    Cli cli;
    CHECK(cli.run({"add", "contest"}, "03.12.26\n") == 1);
    CHECK(cli.err_has("taskmgr: cancelled"));
    CHECK(cli.db.all().empty());
}

TEST_CASE("cli: add asks before saving a deadline in the past") {
    Cli cli;
    CHECK(cli.run({"add", "late", "-d", "30.11.26"}, "n\n") == 1);
    CHECK(cli.db.all().empty());

    CHECK(cli.run({"add", "late", "-d", "30.11.26"}, "y\n") == 0);
    CHECK(cli.db.all().size() == 1);

    cli.interactive = false;
    CHECK(cli.run({"add", "late", "-d", "30.11.26"}) == 0);
    CHECK(cli.err_has("warning: deadline 30.11.26 23:59 has already passed"));
}

namespace {
    void make_tree(Cli& cli) {
        cli.run({"cat", "add", "study", "dev"});
        const CategoryList cats = cli.db.categories();
        const CategoryMask dev = cats.find("dev")->mask();
        const CategoryMask study = cats.find("study")->mask();

        const TaskId goal = cli.db.add({.title = "goal", .categories = dev});
        cli.db.add({.title = "front", .parent_id = goal, .due = parse_due("05.12.26 10:00")});
        const TaskId foo =
            cli.db.add({.title = "foo()", .parent_id = goal, .due = parse_due("02.12.26 10:00")});
        cli.db.set_done(foo, true);
        cli.db.add({.title = "contest", .categories = study, .due = parse_due("03.12.26 18:00")});
        cli.db.add({.title = "lab", .categories = study, .due = parse_due("01.12.26 10:00")});
    }
}

TEST_CASE("cli: ls sorts by nearest deadline and hides done tasks") {
    Cli cli;
    make_tree(cli);
    CHECK(cli.run({"ls"}) == 0);
    CHECK(cli.out == "#5 [ ] lab  01.12.26 10:00  [study]\n"
                     "#4 [ ] contest  03.12.26 18:00  [study]\n"
                     "#1 [1/2] goal  next 05.12.26 10:00  [dev]\n"
                     "#2   [ ] front  05.12.26 10:00  [dev]\n");
}

TEST_CASE("cli: ls --all shows completed tasks") {
    Cli cli;
    make_tree(cli);
    CHECK(cli.run({"ls", "--all"}) == 0);
    CHECK(cli.out_has("#3   [x] foo()"));
}

TEST_CASE("cli: ls filters by category and milestones") {
    Cli cli;
    make_tree(cli);

    CHECK(cli.run({"ls", "--study"}) == 0);
    CHECK(cli.out_has("lab"));
    CHECK(cli.out_has("contest"));
    CHECK_FALSE(cli.out_has("goal"));

    CHECK(cli.run({"ls", "--milestone"}) == 0);
    CHECK(cli.out == "#1 [1/2] goal  next 05.12.26 10:00  [dev]\n"
                     "#2   [ ] front  05.12.26 10:00  [dev]\n");
}

TEST_CASE("cli: ls shows the parent of a matching subtask as context") {
    Cli cli;
    cli.run({"cat", "add", "study", "dev"});
    const CategoryList cats = cli.db.categories();
    const TaskId parent = cli.db.add({.title = "project", .categories = cats.find("dev")->mask()});
    cli.db.add({.title = "report",
                .parent_id = parent,
                .categories = cats.find("study")->mask(),
                .due = parse_due("03.12.26")});

    CHECK(cli.run({"ls", "--study"}) == 0);
    CHECK(cli.out == "#1 [0/1] project  next 03.12.26 23:59  [dev]\n"
                     "#2   [ ] report  03.12.26 23:59  [study]\n");
}

TEST_CASE("cli: ls on an empty list") {
    Cli cli;
    CHECK(cli.run({"ls"}) == 0);
    CHECK(cli.out.empty());
    CHECK(cli.err_has("nothing to do"));
}

TEST_CASE("cli: done marks tasks and reports completed groups") {
    Cli cli;
    make_tree(cli);

    CHECK(cli.run({"done", "2"}) == 0);
    CHECK(cli.out_has("#2 [x] front"));
    CHECK(cli.err_has("group completed"));
    CHECK(cli.out_has("#1 [2/2] goal"));

    CHECK(cli.run({"done", "2", "--undo"}) == 0);
    CHECK_FALSE(cli.db.get(2)->done);
}

TEST_CASE("cli: done keeps going after a bad id") {
    Cli cli;
    make_tree(cli);
    CHECK(cli.run({"done", "99", "1", "4"}) == 1);
    CHECK(cli.err_has("no task #99"));
    CHECK(cli.err_has("is a group"));
    CHECK(cli.db.get(4)->done);
}

TEST_CASE("cli: rm removes a single task without asking") {
    Cli cli;
    make_tree(cli);
    cli.interactive = false;
    CHECK(cli.run({"rm", "5"}) == 0);
    CHECK(cli.out == "removed #5 lab\n");
    CHECK_FALSE(cli.db.get(5).has_value());
}

TEST_CASE("cli: rm asks before removing subtasks") {
    Cli cli;
    make_tree(cli);

    cli.interactive = false;
    CHECK(cli.run({"rm", "1"}) == 1);
    CHECK(cli.err_has("pass --yes"));
    CHECK(cli.db.get(1).has_value());

    cli.interactive = true;
    CHECK(cli.run({"rm", "1"}, "n\n") == 1);
    CHECK(cli.db.get(1).has_value());

    CHECK(cli.run({"rm", "1", "2"}, "y\n") == 0);
    CHECK(cli.out == "removed #1 goal (+2 subtasks)\n");
    CHECK(cli.db.all().size() == 2);
}

TEST_CASE("cli: rm --yes and unknown ids") {
    Cli cli;
    make_tree(cli);
    cli.interactive = false;

    CHECK(cli.run({"rm", "4", "99"}) == 1);
    CHECK(cli.db.get(4).has_value());

    CHECK(cli.run({"rm", "1", "--yes"}) == 0);
    CHECK(cli.db.all().size() == 2);
}

TEST_CASE("cli: edit with flags") {
    Cli cli;
    make_tree(cli);
    cli.interactive = false;

    CHECK(cli.run({"edit", "4", "--title", "contest c++", "-d", "04.12.26 10:00"}) == 0);
    CHECK(cli.out == "#4 [ ] contest c++  04.12.26 10:00  [study]\n");

    CHECK(cli.run({"edit", "4", "--milestone", "--dev"}) == 0);
    CHECK(cli.out == "#4 [ ] contest c++  [dev]\n");

    CHECK(cli.run({"edit", "4", "--no-categories"}) == 0);
    CHECK(cli.out == "#4 [ ] contest c++\n");

    CHECK(cli.run({"edit", "4", "--no-categories", "--dev"}) == 1);
    CHECK(cli.run({"edit", "4"}) == 1);
    CHECK(cli.run({"edit", "99", "-m"}) == 1);
}

TEST_CASE("cli: edit asks for each field, Enter keeps it") {
    Cli cli;
    make_tree(cli);

    CHECK(cli.run({"edit", "4"}, "\n32.12.26\n06.12.26 12:00\n-\n") == 0);
    CHECK(cli.err_has("Title [contest]: "));
    CHECK(cli.err_has("Deadline [03.12.26 18:00]"));
    CHECK(cli.err_has("Categories [study]"));
    CHECK(cli.out == "#4 [ ] contest  06.12.26 12:00\n");

    CHECK(cli.run({"edit", "4"}, "\n\n\n") == 0);
    CHECK(cli.err_has("nothing changed"));
}