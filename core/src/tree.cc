#include <taskmgr/tree.hpp>

#include <algorithm>
#include <utility>

namespace taskmgr {
    namespace {
        std::optional<TimePoint> earliest(std::optional<TimePoint> a, std::optional<TimePoint> b) {
            if (!a) {
                return b;
            }
            if (!b) {
                return a;
            }
            return std::min(*a, *b);
        }
    }

    TaskTree::TaskTree(std::vector<Task> tasks) {
        nodes_.reserve(tasks.size());
        for (Task& task : tasks) {
            const TaskId id = task.id;
            nodes_.emplace(id, Node{std::move(task), {}, {}, {}, 0});
        }

       for (const auto& [id, entry] : nodes_) {
            const auto& parent = entry.task.parent_id;
            if (parent && nodes_.contains(*parent)) {
                nodes_.at(*parent).children.push_back(id);
            } else {
                roots_.push_back(id);
            }
        }

        sort_by_position(roots_);
        for (auto& entry : nodes_) {
            sort_by_position(entry.second.children);
        }

        for (const TaskId root : roots_) {
            compute(root);
        }
    }

    const TaskTree::Node* TaskTree::node(TaskId id) const {
        const auto it = nodes_.find(id);
        return it == nodes_.end() ? nullptr : &it->second;
    }

    void TaskTree::sort_by_position(std::vector<TaskId>& ids) const {
        std::sort(ids.begin(), ids.end(), [this](TaskId a, TaskId b) {
            const Task& ta = nodes_.at(a).task;
            const Task& tb = nodes_.at(b).task;
            return std::pair{ta.position, ta.id} < std::pair{tb.position, tb.id};
        });
    }

    void TaskTree::compute(TaskId id) {
        Node& n = nodes_.at(id);


        if (n.children.empty()) {
            n.progress = {n.task.done ? 1U : 0U, 1};
            n.nearest_due = n.task.done ? std::nullopt : n.task.due;
            n.descendants = 0;
            return;
        }

        Progress progress;
        std::optional<TimePoint> due = n.task.due;
        std::size_t descendants = 0;
        for (const TaskId child_id : n.children) {
            compute(child_id);
            const Node& child = nodes_.at(child_id);
            progress.done += child.progress.done;
            progress.total += child.progress.total;
            descendants += 1 + child.descendants;
            due = earliest(due, child.nearest_due);
        }

        n.progress = progress;
        n.descendants = descendants;
        n.nearest_due = progress.complete() ? std::nullopt : due;
    }

    const Task* TaskTree::find(TaskId id) const {
        const Node* n = node(id);
        return n == nullptr ? nullptr : &n->task;
    }

    const std::vector<TaskId>& TaskTree::children(TaskId id) const {
        static const std::vector<TaskId> none;
        const Node* n = node(id);
        return n == nullptr ? none : n->children;
    }

    bool TaskTree::is_done(TaskId id) const {
        return progress(id).complete();
    }

    Progress TaskTree::progress(TaskId id) const {
        const Node* n = node(id);
        return n == nullptr ? Progress{} : n->progress;
    }

    std::optional<TimePoint> TaskTree::nearest_due(TaskId id) const {
        const Node* n = node(id);
        return n == nullptr ? std::nullopt : n->nearest_due;
    }

    std::size_t TaskTree::descendant_count(TaskId id) const {
        const Node* n = node(id);
        return n == nullptr ? 0 : n->descendants;
    }

    std::vector<TreeRow> TaskTree::flatten(const std::unordered_set<TaskId>& collapsed) const {
        std::vector<TreeRow> rows;
        rows.reserve(nodes_.size());
        for (const TaskId root : roots_) {
            flatten_into(root, 0, collapsed, rows);
        }
        return rows;
    }

    void TaskTree::flatten_into(TaskId id, int depth, const std::unordered_set<TaskId>& collapsed,
                                std::vector<TreeRow>& out) const {
        out.push_back({id, depth});
        if (collapsed.contains(id)) {
            return;
        }
        for (const TaskId child : nodes_.at(id).children) {
            flatten_into(child, depth + 1, collapsed, out);
        }
    }
}