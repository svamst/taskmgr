#include "commands.h"
#include "output.h"
#include "prompt.h"

#include <taskmgr/datetime.h>
#include <taskmgr/error.h>

#include <optional>
#include <ostream>
#include <string>

namespace taskmgr::cli {
    namespace {
        std::optional<std::string> parse_title(std::string_view text) {
            const std::string_view title = trim(text);
            if (title.empty()) {
                return std::nullopt;
            }
            return std::string{title};
        }

        std::optional<TimePoint> resolve_due(Context& ctx, const AddOptions& options) {
            if (options.milestone) {
                return std::nullopt;
            }

            if (options.due) {
                const auto due = parse_due(*options.due);
                if (!due) {
                    throw Error("invalid --due '" + *options.due +
                                "': expected dd.mm.yy or \"dd.mm.yy HH:MM\"");
                }
                return due;
            }

            if (!ctx.interactive) {
                throw Error("--due or --milestone is required when stdin is not a terminal");
            }
            const auto date = ask_until(ctx, "Date (dd.mm.yy): ",
                                        "expected dd.mm.yy, for example 03.12.26", parse_date);
            const auto time = ask_until(ctx, "Time (HH:MM, Enter for 23:59): ",
                                        "expected HH:MM in 24-hour format, for example 18:00",
                                        parse_time);
            return to_time_point(date, time);
        }
    }

    int run_add(Context& ctx, const AddOptions& options) {
        const CategoryList categories = ctx.db.categories();

        NewTask task;
        task.categories = options.categories;

        if (options.title) {
            task.title = *options.title;
        } else {
            if (!ctx.interactive) {
                throw Error("task title is required when stdin is not a terminal");
            }
            task.title = ask_until(ctx, "Title: ", "title must not be empty", parse_title);

            if (options.categories == 0 && !categories.empty()) {
                const std::string names = category_names(categories);
                task.categories = ask_until(
                    ctx, "Categories (" + names + "; Enter for none): ",
                    "unknown category; available: " + names,
                    [&categories](std::string_view text) {
                        return parse_category_list(text, categories);
                    });
            }
        }

        task.due = resolve_due(ctx, options);

        if (task.due && *task.due < ctx.now) {
            const std::string when = format_due(*task.due);
            if (!ctx.interactive) {
                ctx.err << "warning: deadline " << when << " has already passed\n";
            } else if (!confirm(ctx, "Deadline " + when + " has already passed. Add anyway?")) {
                throw Cancelled{};
            }
        }

        const TaskId id = ctx.db.add(task);

        const Task saved = ctx.db.get(id).value();
        write_task(ctx.out, style(ctx.color), ctx.now, TaskView{.task = &saved}, categories);
        return exit_ok;
    }
}
