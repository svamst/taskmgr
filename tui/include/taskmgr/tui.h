#pragma once

#include <taskmgr/storage.h>

#include <filesystem>

namespace taskmgr::tui {
    int run(Storage& db, const std::filesystem::path& database);
}