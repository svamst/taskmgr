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
        template <class T>
        struct Answer {
            bool keep = true;
            T value{};
        };

        struct Changes {
            std::optional<std::string> title;
            std::optional<std::optional<TimePoint>> due;
            std::optional<CategoryMask> categories;

            bool empty() const noexcept { return !title && !due && !categories; }
        };

        Changes from_flags(const EditOptions& options) {
            if (options.no_categories && options.categories != 0) {
                throw Error("--no-categories cannot be combined with category flags");
            }

            Changes changes;
            changes.title = options.title;
            if (options.due) {
                const auto due = parse_due(*options.due);
                if (!due) {
                    throw Error("invalid --due '" + *options.due +
                                "': expected dd.mm.yy or \"dd.mm.yy HH:MM\"");
                }
                changes.due = due;
            }
            if (options.milestone) {
                changes.due = std::optional<TimePoint>{};
            }
            if (options.categories != 0) {
                changes.categories = options.categories;
            }
            if (options.no_categories) {
                changes.categories = CategoryMask{0};
            }
            return changes;
        }

        Changes from_questions(Context& ctx, const Task& task, const CategoryList& categories) {
            Changes changes;

            const auto title = ask_until(
                ctx, "Title [" + task.title + "]: ", "title must not be empty",
                [](std::string_view text) -> std::optional<Answer<std::string>> {
                    const std::string_view value = trim(text);
                    if (value.empty()) {
                        return Answer<std::string>{};
                    }
                    return Answer<std::string>{false, std::string{value}};
                });
            if (!title.keep) {
                changes.title = title.value;
            }

            const std::string current_due = task.due ? format_due(*task.due) : "none";
            const auto due = ask_until(
                ctx, "Deadline [" + current_due + "] (dd.mm.yy [HH:MM], '-' for none): ",
                "expected dd.mm.yy or \"dd.mm.yy HH:MM\", or '-'",
                [](std::string_view text) -> std::optional<Answer<std::optional<TimePoint>>> {
                    const std::string_view value = trim(text);
                    if (value.empty()) {
                        return Answer<std::optional<TimePoint>>{};
                    }
                    if (value == "-") {
                        return Answer<std::optional<TimePoint>>{false, std::nullopt};
                    }
                    if (const auto parsed = parse_due(value)) {
                        return Answer<std::optional<TimePoint>>{false, parsed};
                    }
                    return std::nullopt;
                });
            if (!due.keep) {
                changes.due = due.value;
            }

            if (!categories.empty()) {
                const auto current = categories.names_of(task.categories);
                std::string current_names;
                for (const std::string& name : current) {
                    current_names += current_names.empty() ? name : " " + name;
                }
                const std::string available = category_names(categories);
                const auto picked = ask_until(
                    ctx,
                    "Categories [" + (current_names.empty() ? "none" : current_names) +
                        "] (" + available + "; '-' for none): ",
                    "unknown category; available: " + available,
                    [&categories](std::string_view text) -> std::optional<Answer<CategoryMask>> {
                        const std::string_view value = trim(text);
                        if (value.empty()) {
                            return Answer<CategoryMask>{};
                        }
                        if (value == "-") {
                            return Answer<CategoryMask>{false, 0};
                        }
                        if (const auto mask = parse_category_list(value, categories)) {
                            return Answer<CategoryMask>{false, *mask};
                        }
                        return std::nullopt;
                    });
                if (!picked.keep) {
                    changes.categories = picked.value;
                }
            }
            return changes;
        }
    }

    int run_edit(Context& ctx, const EditOptions& options) {
        const auto task = ctx.db.get(options.id);
        if (!task) {
            throw Error("no task #" + std::to_string(options.id));
        }
        const CategoryList categories = ctx.db.categories();

        Changes changes;
        if (options.any()) {
            changes = from_flags(options);
        } else {
            if (!ctx.interactive) {
                throw Error("nothing to change: pass --title, --due, --milestone or category "
                            "flags");
            }
            changes = from_questions(ctx, *task, categories);
            if (changes.empty()) {
                ctx.err << "nothing changed\n";
                return exit_ok;
            }
        }

        if (changes.due && *changes.due && **changes.due < ctx.now && ctx.interactive &&
            !confirm(ctx, "Deadline " + format_due(**changes.due) +
                              " has already passed. Save anyway?")) {
            throw Cancelled{};
        }

        if (changes.title) {
            ctx.db.rename(options.id, *changes.title);
        }
        if (changes.due) {
            ctx.db.set_due(options.id, *changes.due);
        }
        if (changes.categories) {
            ctx.db.set_categories(options.id, *changes.categories);
        }

        const Task updated = ctx.db.get(options.id).value();
        write_task(ctx.out, style(ctx.color), ctx.now, TaskView{.task = &updated}, categories);
        return exit_ok;
    }
}
