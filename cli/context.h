#pragma once

#include <taskmgr/storage.h>
#include <taskmgr/task.h>

#include <iosfwd>

namespace taskmgr::cli {
    inline constexpr int exit_ok = 0;
    inline constexpr int exit_error = 1;
    inline constexpr int exit_usage = 2;
    
    struct Context {
        Storage& db;

        std::istream& in;
        std::ostream& out;
        std::ostream& err;

        bool interactive = false;

        bool color = false;

        TimePoint now{};
    };
}
