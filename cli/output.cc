#include "output.h"

#include <taskmgr/datetime.h>

#include <cstdlib>
#include <ostream>
#include <string>

#include <unistd.h>

namespace taskmgr::cli {
    namespace {
        constexpr Style colored{
            .reset = "\033[0m",
            .bold = "\033[1m",
            .dim = "\033[2m",
            .red = "\033[31m",
            .yellow = "\033[33m",
            .cyan = "\033[36m",
        };
        constexpr Style plain{};

        void paint(std::ostream& out, std::string_view color, std::string_view text,
                   std::string_view reset) {
            if (color.empty()) {
                out << text;
            } else {
                out << color << text << reset;
            }
        }
    }

    const Style& style(bool color) { return color ? colored : plain; }

    bool color_wanted() {
        const char* no_color = std::getenv("NO_COLOR");
        const bool disabled = no_color != nullptr && *no_color != '\0';
        return !disabled && isatty(STDOUT_FILENO) == 1;
    }

    DueState due_state(TimePoint due, TimePoint now) {
        if (due < now) {
            return DueState::overdue;
        }
        if (local_date(due) == local_date(now)) {
            return DueState::today;
        }
        return DueState::upcoming;
    }

    int id_width(TaskId id) {
        int width = 2;
        for (; id >= 10; id /= 10) {
            ++width;
        }
        return width;
    }

    void write_task(std::ostream& out, const Style& s, TimePoint now, const TaskView& view,
                    const CategoryList& categories, int width) {
        const Task& task = *view.task;
        const bool complete = view.progress ? view.progress->complete() : task.done;

        for (int pad = width - id_width(task.id); pad > 0; --pad) {
            out << ' ';
        }
        paint(out, s.dim, "#" + std::to_string(task.id), s.reset);
        out << ' ';

        for (int level = 0; level < view.depth; ++level) {
            out << "  ";
        }

        if (view.progress) {
            out << '[' << view.progress->done << '/' << view.progress->total << ']';
        } else {
            out << (task.done ? "[x]" : "[ ]");
        }
        out << ' ';

        paint(out, complete || view.context ? s.dim : s.bold, task.title, s.reset);

        if (task.due) {
            std::string_view color = s.dim;
            if (!complete) {
                switch (due_state(*task.due, now)) {
                case DueState::overdue:
                    color = s.red;
                    break;
                case DueState::today:
                    color = s.yellow;
                    break;
                case DueState::upcoming:
                    color = {};
                    break;
                }
            }
            out << "  ";
            paint(out, color, format_due(*task.due), s.reset);
        } else if (view.next_due) {
            out << "  ";
            paint(out, s.dim, "next " + format_due(*view.next_due), s.reset);
        }

        bool first = true;
        for (const Category& category : categories) {
            if ((task.categories & category.mask()) == 0) {
                continue;
            }
            out << (first ? "  " : " ");
            if (first) {
                out << s.cyan << '[';
                first = false;
            }
            out << category.name;
        }
        if (!first) {
            out << ']' << s.reset;
        }

        out << '\n';
    }
}
