#pragma once

#include "context.h"

#include <taskmgr/task.h>

#include <optional>
#include <string>
#include <vector>

namespace taskmgr::cli {
    int run_cat_ls(Context& ctx, bool plain);
    int run_cat_add(Context& ctx, const std::vector<std::string>& names);
    int run_cat_rm(Context& ctx, const std::vector<std::string>& names);
    int run_cat_rename(Context& ctx, const std::string& from, const std::string& to);

    struct AddOptions {
        std::optional<std::string> title{};
        std::optional<std::string> due{};
        bool milestone = false;
        CategoryMask categories = 0;
    };
    int run_add(Context& ctx, const AddOptions& options);

    struct LsOptions {
        bool all = false;
        bool milestones = false;
        CategoryMask categories = 0;
    };
    int run_ls(Context& ctx, const LsOptions& options);

    struct DoneOptions {
        std::vector<TaskId> ids{};
        bool undo = false;
    };
    int run_done(Context& ctx, const DoneOptions& options);
  
    struct RmOptions {
        std::vector<TaskId> ids{};
        bool yes = false;
    };
    int run_rm(Context& ctx, const RmOptions& options);

    struct EditOptions {
        TaskId id = 0;
        std::optional<std::string> title{};
        std::optional<std::string> due{};
        bool milestone = false;
        CategoryMask categories = 0;
        bool no_categories = false;

        bool any() const noexcept {
            return title || due || milestone || categories != 0 || no_categories;
        }
    };
    int run_edit(Context& ctx, const EditOptions& options);
}
