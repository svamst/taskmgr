#include "cli.h"

#include "commands.h"

#include <taskmgr/categories.h>
#include <taskmgr/error.h>
#include <taskmgr/version.h>
#include <taskmgr/tui.h>

#include <CLI/CLI.hpp>

#include <ostream>
#include <string>
#include <vector>

namespace taskmgr::cli {
    namespace {
        void add_category_flags(CLI::App& command, const CategoryList& categories,
                                CategoryMask& mask) {
            for (const Category& category : categories) {
                const std::string flag = "--" + category.name;

                if (command.get_option_no_throw(flag) != nullptr) {
                    continue;
                }

                command
                    .add_flag_callback(
                        flag, [&mask, bit = category.mask()] { mask |= bit; },
                        "category '" + category.name + "'")
                    ->group("Categories");
            }
        }

        std::string join_words(const std::vector<std::string>& words) {
            std::string result;
            for (const std::string& word : words) {
                if (!result.empty()) {
                    result += ' ';
                }
                result += word;
            }
            return result;
        }

        std::string category_flags_hint(const CategoryList& categories) {
            std::string hint;
            for (const Category& category : categories) {
                hint += hint.empty() ? "--" : ", --";
                hint += category.name;
            }
            return hint;
        }
    }

    int run(int argc, const char* const* argv, Context& ctx) {
        const CategoryList categories = ctx.db.categories();

        CLI::App app{"Task manager", "taskmgr"};
        app.set_version_flag("--version", std::string{version}, "Print version and exit");
        app.require_subcommand(0, 1);
        app.footer("Examples:\n"
                   "  taskmgr cat add study\n"
                   "  taskmgr add \"contest c++\" --study --due \"03.12.26 18:00\"\n"
                   "  taskmgr add \"big goal\" --milestone\n"
                   "  taskmgr ls --study\n"
                   "  taskmgr done 3");

        CLI::App* cat = app.add_subcommand("cat", "Manage categories");
        cat->require_subcommand(1);

        bool cat_plain = false;
        CLI::App* cat_ls = cat->add_subcommand("ls", "List categories");
        cat_ls->add_flag("--plain", cat_plain, "Names only, one per line (for scripts)");

        std::vector<std::string> cat_add_names;
        CLI::App* cat_add = cat->add_subcommand("add", "Create categories");
        cat_add->add_option("names", cat_add_names, "Category names")->required();

        std::vector<std::string> cat_rm_names;
        CLI::App* cat_rm = cat->add_subcommand("rm", "Remove categories (tasks stay)");
        cat_rm->add_option("names", cat_rm_names, "Category names")->required();

        std::string cat_from;
        std::string cat_to;
        CLI::App* cat_rename = cat->add_subcommand("rename", "Rename a category");
        cat_rename->add_option("old", cat_from, "Current name")->required();
        cat_rename->add_option("new", cat_to, "New name")->required();

        AddOptions add_options;
        std::vector<std::string> add_title;
        std::string add_due;
        CLI::App* add = app.add_subcommand("add", "Add a task");
        CLI::Option* add_title_opt =
            add->add_option("title", add_title, "Task title (asked if omitted)");
        CLI::Option* add_due_opt =
            add->add_option("-d,--due", add_due, "Deadline: dd.mm.yy [HH:MM] (time defaults to 23:59)");
        CLI::Option* add_milestone_opt =
            add->add_flag("-m,--milestone", add_options.milestone, "No deadline");
        add_due_opt->excludes(add_milestone_opt);
        add_category_flags(*add, categories, add_options.categories);

        LsOptions ls_options;
        CLI::App* ls = app.add_subcommand("ls", "Show tasks as a tree");
        ls->add_flag("-a,--all", ls_options.all, "Include completed tasks");
        ls->add_flag("-m,--milestone", ls_options.milestones, "Only milestones");
        add_category_flags(*ls, categories, ls_options.categories);

        DoneOptions done_options;
        CLI::App* done = app.add_subcommand("done", "Mark tasks as done");
        done->add_option("ids", done_options.ids, "Task numbers")
            ->required()
            ->check(CLI::PositiveNumber);
        done->add_flag("-u,--undo", done_options.undo, "Mark as not done");

        RmOptions rm_options;
        CLI::App* rm = app.add_subcommand("rm", "Remove tasks with their subtasks");
        rm->add_option("ids", rm_options.ids, "Task numbers")
            ->required()
            ->check(CLI::PositiveNumber);
        rm->add_flag("-y,--yes", rm_options.yes, "Do not ask for confirmation");

        EditOptions edit_options;
        std::string edit_title;
        std::string edit_due;
        CLI::App* edit = app.add_subcommand("edit", "Change a task (asks for each field if no flags)");
        edit->add_option("id", edit_options.id, "Task number")
            ->required()
            ->check(CLI::PositiveNumber);
        CLI::Option* edit_title_opt = edit->add_option("-t,--title", edit_title, "New title");
        CLI::Option* edit_due_opt =
            edit->add_option("-d,--due", edit_due, "New deadline: dd.mm.yy [HH:MM]");
        CLI::Option* edit_milestone_opt =
            edit->add_flag("-m,--milestone", edit_options.milestone, "Remove the deadline");
        edit_due_opt->excludes(edit_milestone_opt);
        edit->add_flag("--no-categories", edit_options.no_categories, "Remove all categories");
        add_category_flags(*edit, categories, edit_options.categories);

        try {
            app.parse(argc, argv);
        } catch (const CLI::ParseError& e) {
            if (app.exit(e, ctx.out, ctx.err) == 0) {
                return exit_ok;
            }
            if (dynamic_cast<const CLI::ExtrasError*>(&e) != nullptr && !categories.empty()) {
                ctx.err << "Categories: " << category_flags_hint(categories) << '\n';
            }
            return exit_usage;
        }

        try {
            if (*cat_ls) {
                return run_cat_ls(ctx, cat_plain);
            }
            if (*cat_add) {
                return run_cat_add(ctx, cat_add_names);
            }
            if (*cat_rm) {
                return run_cat_rm(ctx, cat_rm_names);
            }
            if (*cat_rename) {
                return run_cat_rename(ctx, cat_from, cat_to);
            }
            if (*add) {
                if (add_title_opt->count() > 0) {
                    add_options.title = join_words(add_title);
                }
                if (add_due_opt->count() > 0) {
                    add_options.due = add_due;
                }
                return run_add(ctx, add_options);
            }
            if (*ls) {
                return run_ls(ctx, ls_options);
            }
            if (*done) {
                return run_done(ctx, done_options);
            }
            if (*rm) {
                return run_rm(ctx, rm_options);
            }
            if (*edit) {
                if (edit_title_opt->count() > 0) {
                    edit_options.title = edit_title;
                }
                if (edit_due_opt->count() > 0) {
                    edit_options.due = edit_due;
                }
                return run_edit(ctx, edit_options);
            }

            //ctx.out << app.help();
            if (ctx.terminal) {
                return tui::run(ctx.db, ctx.db_path);
            }
            ctx.out << app.help();
            return exit_ok;
        } catch (const Error& e) {
            ctx.err << "taskmgr: " << e.what() << '\n';
            return exit_error;
        }
    }
}
