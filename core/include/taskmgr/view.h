#pragma once

#include <taskmgr/task.h>
#include <taskmgr/tree.h>

#include <string_view>
#include <unordered_set>
#include <vector>

namespace taskmgr {
    struct ViewFilter {
        bool show_done = false;
        bool milestones_only = false;
        CategoryMask categories = 0;
        
        std::string_view text{};

        const std::unordered_set<TaskId>* pinned = nullptr;
    };

    struct ViewRow {
        TaskId id = 0;
        int depth = 0;
        bool context = false;
    };

    std::vector<ViewRow> visible_rows(const TaskTree& tree, const ViewFilter& filter,
                                      const std::unordered_set<TaskId>& collapsed = {});

    bool contains_ignore_case(std::string_view text, std::string_view query);
}