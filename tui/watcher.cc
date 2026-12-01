#include "watcher.h"

#include <array>
#include <cerrno>
#include <cstdint>
#include <cstring>

#include <poll.h>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <unistd.h>

namespace taskmgr::tui {
    namespace {
        constexpr int debounce_ms = 100;

        constexpr int tick_ms = 60'000;
    }

    Watcher::Watcher(const std::filesystem::path& database, std::function<void()> on_change)
        : file_(database.filename().string()), on_change_(std::move(on_change)) {
        inotify_ = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
        if (inotify_ >= 0) {
            const std::filesystem::path dir =
                database.has_parent_path() ? database.parent_path() : std::filesystem::path{"."};
            if (inotify_add_watch(inotify_, dir.c_str(),
                                  IN_MODIFY | IN_CLOSE_WRITE | IN_CREATE | IN_MOVED_TO) < 0) {
                close(inotify_);
                inotify_ = -1;
            }
        }
        wake_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);

        thread_ = std::thread{[this] { run(); }};
    }

    Watcher::~Watcher() {
        const std::uint64_t one = 1;
        if (wake_ >= 0) {
            [[maybe_unused]] const auto written = write(wake_, &one, sizeof one);
        }
        if (thread_.joinable()) {
            thread_.join();
        }
        if (inotify_ >= 0) {
            close(inotify_);
        }
        if (wake_ >= 0) {
            close(wake_);
        }
    }

    bool Watcher::drain() {
        alignas(inotify_event) std::array<char, 4096> buffer{};
        bool relevant = false;

        for (;;) {
            const ssize_t length = read(inotify_, buffer.data(), buffer.size());
            if (length <= 0) {
                break;
            }
            for (ssize_t offset = 0; offset < length;) {
                const auto* event = reinterpret_cast<const inotify_event*>(buffer.data() + offset);
                if (event->len > 0 && std::strncmp(event->name, file_.c_str(), file_.size()) == 0) {
                    relevant = true;
                }
                offset += static_cast<ssize_t>(sizeof(inotify_event) + event->len);
            }
        }
        return relevant;
    }

    void Watcher::run() {
        std::array<pollfd, 2> fds{};
        fds[0] = {wake_, POLLIN, 0};
        fds[1] = {inotify_, POLLIN, 0};
        const nfds_t count = inotify_ >= 0 ? 2 : 1;

        bool dirty = false;
        for (;;) {
            const int ready = poll(fds.data(), count, dirty ? debounce_ms : tick_ms);
            if (ready < 0) {
                if (errno == EINTR) {
                    continue;
                }
                return;
            }
            if (ready == 0) {
                dirty = false;
                on_change_();
                continue;
            }
            if ((fds[0].revents & POLLIN) != 0) {
                return;
            }
            if (count == 2 && (fds[1].revents & POLLIN) != 0 && drain()) {
                dirty = true;
            }
        }
    }
}