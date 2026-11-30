#pragma once

#include <taskmgr/task.h>

#include <cstddef>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace taskmgr {
    struct Progress {
        std::size_t done = 0;
        std::size_t total = 0;

        bool complete() const noexcept { return total > 0 && done == total; }
    };

    struct TreeRow {
        TaskId id = 0;
        int depth = 0;
    };

    class TaskTree {
    private:
        struct Node {
            Task task;
            std::vector<TaskId> children;
            Progress progress;
            std::optional<TimePoint> nearest_due;
            std::size_t descendants = 0;
        };

        const Node* node(TaskId id) const;
        void sort_by_position(std::vector<TaskId>& ids) const;
        void compute(TaskId id);
        void flatten_into(TaskId id, int depth, const std::unordered_set<TaskId>& collapsed,
                        std::vector<TreeRow>& out) const;

        std::unordered_map<TaskId, Node> nodes_;
        std::vector<TaskId> roots_;
    public:
        TaskTree() = default;
        explicit TaskTree(std::vector<Task> tasks);

        const Task* find(TaskId id) const;

        const std::vector<TaskId>& roots() const noexcept { return roots_; }
        const std::vector<TaskId>& children(TaskId id) const;

        bool is_group(TaskId id) const { return !children(id).empty(); }

        bool is_done(TaskId id) const;
        Progress progress(TaskId id) const;

        std::optional<TimePoint> nearest_due(TaskId id) const;

        std::size_t descendant_count(TaskId id) const;

        std::vector<TreeRow> flatten(const std::unordered_set<TaskId>& collapsed = {}) const;

        std::size_t size() const noexcept { return nodes_.size(); }
    };
}