#include "commands.h"
#include "output.h"

#include <taskmgr/categories.h>
#include <taskmgr/error.h>
#include <taskmgr/tree.h>

#include <algorithm>
#include <array>
#include <bit>
#include <ostream>
#include <string>
#include <vector>

namespace taskmgr::cli {
    namespace {
        std::array<std::size_t, max_categories> count_by_category(const Storage& db,
                                                                  bool only_open) {
            std::array<std::size_t, max_categories> counts{};
            std::vector<Task> tasks = db.all();

            const TaskTree tree = only_open ? TaskTree{tasks} : TaskTree{};

            for (const Task& task : tasks) {
                if (only_open && tree.is_done(task.id)) {
                    continue;
                }
                
                for (CategoryMask mask = task.categories; mask != 0; mask &= mask - 1) {
                    ++counts[static_cast<std::size_t>(std::countr_zero(mask))];
                }
            }
            return counts;
        }

        void require_existing(const CategoryList& categories,
                              const std::vector<std::string>& names) {
            for (const std::string& name : names) {
                if (categories.find(name) == nullptr) {
                    throw Error("unknown category '" + name + "'");
                }
            }
        }
    }

    int run_cat_ls(Context& ctx, bool plain) {
        const CategoryList categories = ctx.db.categories();

        if (plain) {
            for (const Category& category : categories) {
                ctx.out << category.name << '\n';
            }
            return exit_ok;
        }

        if (categories.empty()) {
            ctx.err << "no categories yet; create one: taskmgr cat add <name>\n";
            return exit_ok;
        }

        const auto open = count_by_category(ctx.db, /*only_open=*/true);

        std::size_t name_width = 0;
        for (const Category& category : categories) {
            name_width = std::max(name_width, category.name.size());
        }

        const Style& s = style(ctx.color);
        for (const Category& category : categories) {
            ctx.out << s.cyan << category.name << s.reset
                    << std::string(name_width - category.name.size() + 2, ' ')
                    << open[static_cast<std::size_t>(category.bit)] << " open\n";
        }
        return exit_ok;
    }

    int run_cat_add(Context& ctx, const std::vector<std::string>& names) {
        const CategoryList existing = ctx.db.categories();

        for (auto it = names.begin(); it != names.end(); ++it) {
            if (auto error = category_name_error(*it)) {
                throw Error(*error);
            }
            const bool repeated = std::find(names.begin(), it, *it) != it;
            if (repeated || existing.find(*it) != nullptr) {
                throw Error("category '" + *it + "' already exists");
            }
        }

        for (const std::string& name : names) {
            ctx.db.add_category(name);
            ctx.out << "added category '" << name << "' (use --" << name << ")\n";
        }
        return exit_ok;
    }

    int run_cat_rm(Context& ctx, const std::vector<std::string>& names) {
        const CategoryList categories = ctx.db.categories();
        require_existing(categories, names);

        const auto counts = count_by_category(ctx.db, /*only_open=*/false);

        for (const std::string& name : names) {
            const Category* category = categories.find(name);
            const std::size_t affected = counts[static_cast<std::size_t>(category->bit)];
            ctx.db.remove_category(name);
            ctx.out << "removed category '" << name << "'";
            if (affected > 0) {
                ctx.out << " (from " << affected << (affected == 1 ? " task" : " tasks") << ')';
            }
            ctx.out << '\n';
        }
        return exit_ok;
    }

    int run_cat_rename(Context& ctx, const std::string& from, const std::string& to) {
        ctx.db.rename_category(from, to);
        ctx.out << "renamed category '" << from << "' to '" << to << "'\n";
        return exit_ok;
    }
}
