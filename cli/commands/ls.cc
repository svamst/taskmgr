#include "commands.h"
#include "output.h"

#include <taskmgr/tree.h>

#include <algorithm>
#include <ostream>
#include <vector>

namespace taskmgr::cli {
    namespace {
        struct Row {
            TaskId id = 0;
            int depth = 0;
            bool context = false;
        };

        class Collector {
        private:
            const TaskTree& tree_;
            const LsOptions& options_;
            std::vector<Row>& rows_;

            bool matches(const Task& task) const {
                if (options_.milestones && !task.is_milestone()) {
                    return false;
                }
                if (options_.categories != 0 && (task.categories & options_.categories) == 0) {
                    return false;
                }
                return true;
            }

        public:
            Collector(const TaskTree& tree, const LsOptions& options, std::vector<Row>& rows)
                : tree_(tree), options_(options), rows_(rows) {}

            bool collect(TaskId id, int depth, bool inside_match) {
                if (!options_.all && tree_.is_done(id)) {
                    return false;
                }

                const bool match = inside_match || matches(*tree_.find(id));

                const std::size_t position = rows_.size();
                rows_.push_back({id, depth, !match});

                bool any_child = false;
                for (const TaskId child : tree_.children(id)) {
                    if (collect(child, depth + 1, match)) {
                        any_child = true;
                    }
                }

                if (!match && !any_child) {
                    rows_.resize(position);
                    return false;
                }
                return true;
            }
        };
    }

    int run_ls(Context& ctx, const LsOptions& options) {
        const CategoryList categories = ctx.db.categories();
        const TaskTree tree{ctx.db.all()};

        std::vector<TaskId> roots = tree.roots();
        std::stable_sort(roots.begin(), roots.end(), [&tree](TaskId a, TaskId b) {
            const auto due_a = tree.nearest_due(a);
            const auto due_b = tree.nearest_due(b);
            if (due_a && due_b) {
                return *due_a < *due_b;
            }
            return due_a.has_value() && !due_b.has_value();
        });

        std::vector<Row> rows;
        rows.reserve(tree.size());
        Collector collector{tree, options, rows};
        for (const TaskId root : roots) {
            collector.collect(root, 0, false);
        }

        if (rows.empty()) {
            ctx.err << (options.all ? "no tasks\n" : "nothing to do (use --all to see completed)\n");
            return exit_ok;
        }

        int width = 0;
        for (const Row& row : rows) {
            width = std::max(width, id_width(row.id));
        }

        const Style& s = style(ctx.color);
        for (const Row& row : rows) {
            const Task& task = *tree.find(row.id);
            const bool group = tree.is_group(row.id);

            TaskView view;
            view.task = &task;
            view.depth = row.depth;
            view.context = row.context;
            if (group) {
                view.progress = tree.progress(row.id);
                if (!task.due) {
                    view.next_due = tree.nearest_due(row.id);
                }
            }
            write_task(ctx.out, s, ctx.now, view, categories, width);
        }
        return exit_ok;
    }
}
