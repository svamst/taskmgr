#pragma once

#include <filesystem>

namespace taskmgr {
    std::filesystem::path data_dir();
    std::filesystem::path config_dir();
    std::filesystem::path database_path();
}