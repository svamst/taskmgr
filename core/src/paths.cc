#include <taskmgr/error.h>
#include <taskmgr/paths.h>

#include <pwd.h>
#include <unistd.h>

#include <cstdlib>
#include <optional>

namespace fs = std::filesystem;

namespace taskmgr {
    namespace {
        std::optional<fs::path> absolute_env_path(const char* name) {
            const char* value = std::getenv(name);
            if (value == nullptr || *value == '\0') {
                return std::nullopt;
            }
            fs::path path{value};
            if (path.is_relative()) {
                return std::nullopt;
            }
            return path;
        }

        fs::path home_dir() {
            if (auto home = absolute_env_path("HOME")) {
                return *home;
            }
            if (const passwd* pw = getpwuid(getuid()); pw != nullptr && pw->pw_dir != nullptr) {
                return pw->pw_dir;
            }
            throw Error("cannot determine home directory: HOME is not set");
        }

        fs::path xdg_dir(const char* variable, const fs::path& fallback) {
            if (auto base = absolute_env_path(variable)) {
                return *base / "taskmgr";
            }
            return home_dir() / fallback / "taskmgr";
        }

    }

    fs::path data_dir() {
        return xdg_dir("XDG_DATA_HOME", fs::path{".local"} / "share");
    }

    fs::path config_dir() {
        return xdg_dir("XDG_CONFIG_HOME", ".config");
    }

    fs::path database_path() {
        if (const char* value = std::getenv("TASKMGR_DB"); value != nullptr && *value != '\0') {
            return value;
        }
        return data_dir() / "tasks.db";
    }
}