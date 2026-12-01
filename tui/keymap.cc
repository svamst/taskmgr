#include "keymap.h"

#include <array>

namespace taskmgr::tui {
    namespace {
        constexpr std::array table = {
            Binding{"j", Action::down, "down (calendar: next week)"},
            Binding{"k", Action::up, "up (calendar: previous week)"},
            Binding{"gg", Action::top, "first task"},
            Binding{"G", Action::bottom, "last task"},
            Binding{"h", Action::left, "previous tab (calendar: previous day)"},
            Binding{"l", Action::right, "next tab (calendar: next day)"},
            Binding{"<Tab>", Action::toggle, "done / not done; fold a group"},
            Binding{"n", Action::new_sibling, "new task next to the selected one"},
            Binding{"N", Action::new_child, "new subtask inside the selected one"},
            Binding{"r", Action::rename, "rename"},
            Binding{"t", Action::due, "change deadline"},
            Binding{"c", Action::categories, "change categories"},
            Binding{"dd", Action::remove, "delete"},
            Binding{"w", Action::week, "week calendar"},
            Binding{"m", Action::month, "month calendar"},
            Binding{"<Enter>", Action::open, "calendar: show tasks of the day"},
            Binding{"<Esc>", Action::back, "back to the list / clear search"},
            Binding{"/", Action::search, "search"},
            Binding{"?", Action::help, "this help"},
            Binding{"q", Action::quit, "quit"},
            Binding{"<Down>", Action::down, ""},
            Binding{"<Up>", Action::up, ""},
            Binding{"<Left>", Action::left, ""},
            Binding{"<Right>", Action::right, ""},
        };
    }

    std::span<const Binding> Keymap::bindings() { return table; }

    std::optional<Command> Keymap::feed(std::string_view key) {
        if (pending_.empty() && key.size() == 1 && key[0] >= '1' && key[0] <= '9') {
            return Command{Action::select_tab, key[0] - '1'};
        }

        pending_ += key;

        bool is_prefix = false;
        for (const Binding& binding : table) {
            if (binding.keys == pending_) {
                pending_.clear();
                return Command{binding.action};
            }
            if (binding.keys.size() > pending_.size() && binding.keys.starts_with(pending_)) {
                is_prefix = true;
            }
        }

        if (!is_prefix) {
            pending_.clear();
        }
        return std::nullopt;
    }
}