#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

namespace taskmgr {
    using TaskId = std::int64_t;

    using CategoryMask = std::uint64_t;

    using TimePoint = std::chrono::sys_seconds;
    struct Task {
        TaskId id = 0;
        std::optional<TaskId> parent_id{};
        std::string title{};
        CategoryMask categories = 0;
        std::optional<TimePoint> due{};
        bool done = false;
        std::int64_t position = 0;
        bool is_milestone() const noexcept { return !due.has_value(); }
    };

    struct NewTask {
        std::string title{};
        std::optional<TaskId> parent_id{};
        std::optional<CategoryMask> categories{};
        std::optional<TimePoint> due{};
    };
    struct TaskPatch {
        std::optional<std::string> title{};
        
        std::optional<std::optional<TimePoint>> due{};
        std::optional<CategoryMask> categories{};

        bool empty() const noexcept { return !title && !due && !categories; }
    };
}