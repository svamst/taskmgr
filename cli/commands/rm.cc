#include "commands.h"
#include "prompt.h"

#include <taskmgr/error.h>
#include <taskmgr/tree.h>

#include <algorithm>
#include <ostream>
#include <string>
#include <unordered_set>
#include <vector>

namespace taskmgr::cli {
    int run_rm(Context& ctx, const RmOptions& options) {
        const TaskTree tree{ctx.db.all()};

        const std::unordered_set<TaskId> requested(options.ids.begin(), options.ids.end());
        std::vector<TaskId> targets;
        targets.reserve(options.ids.size());
        std::size_t subtasks = 0;

        for (const TaskId id : options.ids) {
            const Task* task = tree.find(id);
            if (task == nullptr) {
                throw Error("no task #" + std::to_string(id));
            }

            bool covered = std::find(targets.begin(), targets.end(), id) != targets.end();
            for (auto parent = task->parent_id; parent && !covered;
                 parent = tree.find(*parent)->parent_id) {
                covered = requested.contains(*parent);
            }
            if (covered) {
                continue;
            }

            targets.push_back(id);
            subtasks += tree.descendant_count(id);
        }

        if (subtasks > 0 && !options.yes) {
            const std::string what = std::to_string(subtasks) +
                                     (subtasks == 1 ? " subtask" : " subtasks");
            if (!ctx.interactive) {
                throw Error("this would also delete " + what + "; pass --yes to confirm");
            }
            if (!confirm(ctx, "This will also delete " + what + ". Continue?")) {
                throw Cancelled{};
            }
        }

        for (const TaskId id : targets) {
            ctx.db.remove(id);
            ctx.out << "removed #" << id << ' ' << tree.find(id)->title;
            if (const std::size_t n = tree.descendant_count(id); n > 0) {
                ctx.out << " (+" << n << (n == 1 ? " subtask)" : " subtasks)");
            }
            ctx.out << '\n';
        }
        return exit_ok;
    }
}
