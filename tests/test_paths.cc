#include <taskmgr/paths.h>

#include <doctest/doctest.h>

#include <cstdlib>
#include <optional>
#include <string>

using namespace taskmgr;

namespace {
    class EnvGuard {
    private:
        const char* name_;
        std::optional<std::string> old_;
    public:
        EnvGuard(const char* name, const char* value) : name_(name) {
            if (const char* old = std::getenv(name)) {
                old_ = old;
            }
            if (value != nullptr) {
                setenv(name, value, 1);
            } else {
                unsetenv(name);
            }
        }
        ~EnvGuard() {
            if (old_) {
                setenv(name_, old_->c_str(), 1);
            } else {
                unsetenv(name_);
            }
        }
        EnvGuard(const EnvGuard&) = delete;
        EnvGuard& operator=(const EnvGuard&) = delete;
    };
}

TEST_CASE("paths: XDG variables are used when set") {
    const EnvGuard data{"XDG_DATA_HOME", "/xdg/data"};
    const EnvGuard config{"XDG_CONFIG_HOME", "/xdg/config"};
    const EnvGuard db{"TASKMGR_DB", nullptr};

    CHECK(data_dir() == "/xdg/data/taskmgr");
    CHECK(config_dir() == "/xdg/config/taskmgr");
    CHECK(database_path() == "/xdg/data/taskmgr/tasks.db");
}

TEST_CASE("paths: fall back to HOME when XDG is unset") {
    const EnvGuard home{"HOME", "/home/someone"};
    const EnvGuard data{"XDG_DATA_HOME", nullptr};
    const EnvGuard config{"XDG_CONFIG_HOME", nullptr};
    const EnvGuard db{"TASKMGR_DB", nullptr};

    CHECK(data_dir() == "/home/someone/.local/share/taskmgr");
    CHECK(config_dir() == "/home/someone/.config/taskmgr");
    CHECK(database_path() == "/home/someone/.local/share/taskmgr/tasks.db");
}

TEST_CASE("paths: empty or relative XDG values are ignored") {
    const EnvGuard home{"HOME", "/home/someone"};

    {
        const EnvGuard data{"XDG_DATA_HOME", ""};
        CHECK(data_dir() == "/home/someone/.local/share/taskmgr");
    }
    {
        const EnvGuard data{"XDG_DATA_HOME", "relative/path"};
        CHECK(data_dir() == "/home/someone/.local/share/taskmgr");
    }
}

TEST_CASE("paths: TASKMGR_DB overrides the database location") {
    const EnvGuard db{"TASKMGR_DB", "/tmp/dev.db"};
    CHECK(database_path() == "/tmp/dev.db");

    const EnvGuard relative{"TASKMGR_DB", "dev.db"};
    CHECK(database_path() == "dev.db");
}
