#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <thread>

namespace taskmgr::tui {
    class Watcher {
    private:
        int inotify_ = -1;
        int wake_ = -1;
        std::string file_;
        std::function<void()> on_change_;
        std::thread thread_;

        void run();
        bool drain();

    public:
        Watcher(const std::filesystem::path& database, std::function<void()> on_change);
        ~Watcher();

        Watcher(const Watcher&) = delete;
        Watcher& operator=(const Watcher&) = delete;
    };
}