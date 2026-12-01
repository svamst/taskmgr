#include "commands.h"
#include "output.h"

#include <taskmgr/error.h>
#include <taskmgr/tree.h>

#include <optional>
#include <ostream>
#include <unordered_set>
#include <vector>

namespace taskmgr::cli {
    int run_done(Context& ctx, const DoneOptions& options) {
        const CategoryList categories = ctx.db.categories();
        const Style& s = style(ctx.color);

        int code = exit_ok;
        std::vector<TaskId> changed;
        changed.reserve(options.ids.size());

        for (const TaskId id : options.ids) {
            try {
                ctx.db.set_done(id, !options.undo);
                changed.push_back(id);
            } catch (const Error& e) {
                ctx.err << "taskmgr: " << e.what() << '\n';
                code = exit_error;
            }
        }

        if (changed.empty()) {
            return code;
        }

        const TaskTree tree{ctx.db.all()};
        for (const TaskId id : changed) {
            write_task(ctx.out, s, ctx.now, TaskView{.task = tree.find(id)}, categories);
        }

        if (!options.undo) {
            std::unordered_set<TaskId> reported;
            for (const TaskId id : changed) {
                std::optional<TaskId> parent = tree.find(id)->parent_id;
                while (parent) {
                    const TaskId group = *parent;
                    if (!tree.is_done(group)) {
                        break;
                    }
                    if (reported.insert(group).second) {
                        ctx.err << "group completed:\n";
                        write_task(ctx.out, s, ctx.now,
                                   TaskView{.task = tree.find(group),
                                            .progress = tree.progress(group)},
                                   categories);
                    }
                    parent = tree.find(group)->parent_id;
                }
            }
        }
        return code;
    }
}
