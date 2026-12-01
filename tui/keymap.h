#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace taskmgr::tui {
    enum class Action : std::uint8_t {
        down,
        up,
        top,
        bottom,
        left,
        right,
        select_tab,
        toggle,
        new_sibling,
        new_child,
        rename,
        due,
        categories,
        remove,
        week,
        month,
        open,
        back,
        search,
        help,
        quit,
    };

    struct Command {
        Action action;
        int index = 0;
    };

    struct Binding {
        std::string_view keys;
        Action action;
        std::string_view help;
    };

    class Keymap {
    private:
        std::string pending_;

    public:
        std::optional<Command> feed(std::string_view key);

        const std::string& pending() const noexcept { return pending_; }
        void reset() noexcept { pending_.clear(); }

        static std::span<const Binding> bindings();
    };
}
