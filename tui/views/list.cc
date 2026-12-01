#include "../views.h"

#include <taskmgr/datetime.h>

#include <ftxui/screen/color.hpp>

#include <algorithm>
#include <string>

namespace taskmgr::tui {
    namespace {
        using namespace ftxui;

        int digits(TaskId id) {
            int count = 1;
            for (; id >= 10; id /= 10) {
                ++count;
            }
            return count;
        }

        Element render_row(const Model& model, const ViewRow& row, bool selected, int id_width) {
            const TaskTree& tree = model.tree();
            const Task& task = *tree.find(row.id);
            const bool group = tree.is_group(row.id);
            const Progress progress = tree.progress(row.id);
            const bool complete = group ? progress.complete() : task.done;

            Elements cells;

            const std::string id = "#" + std::to_string(task.id);
            cells.push_back(text(std::string(static_cast<std::size_t>(id_width + 1) - id.size(), ' ') +
                                 id + " ") |
                            dim);

            std::string indent(static_cast<std::size_t>(row.depth) * 2, ' ');
            if (group) {
                indent += model.collapsed(row.id) ? "▸ " : "▾ ";
            } else {
                indent += "  ";
            }
            cells.push_back(text(indent));

            const std::string mark = group ? "[" + std::to_string(progress.done) + "/" +
                                                 std::to_string(progress.total) + "]"
                                           : (task.done ? "[x]" : "[ ]");
            cells.push_back(text(mark + " "));

            Element title = text(task.title);
            if (complete || row.context) {
                title = title | dim;
            }
            cells.push_back(title);

            cells.push_back(filler());

            if (task.due) {
                Element due = text(" " + format_due(*task.due));
                if (complete) {
                    due = due | dim;
                } else if (const DueState state = due_state(*task.due, model.now());
                           state == DueState::overdue) {
                    due = due | color(Color::Red);
                } else if (state == DueState::today) {
                    due = due | color(Color::Yellow);
                }
                cells.push_back(due);
            } else if (group) {
                if (const auto next = tree.nearest_due(row.id)) {
                    cells.push_back(text(" next " + format_due(*next)) | dim);
                }
            }

            const auto names = model.categories().names_of(task.categories);
            if (!names.empty()) {
                std::string joined;
                for (const std::string& name : names) {
                    joined += joined.empty() ? name : " " + name;
                }
                cells.push_back(text(" [" + joined + "]") | color(Color::Cyan));
            }

            Element line = hbox(std::move(cells));
            if (selected) {
                line = line | inverted | focus;
            }
            return line;
        }
    }

    Element render_list(const Model& model) {
        const auto& rows = model.rows();
        if (rows.empty()) {
            const std::string message = model.search().empty()
                                            ? "nothing here — press n to add a task"
                                            : "nothing matches the search — Esc to clear";
            return text(message) | dim | center | flex;
        }

        int id_width = 0;
        for (const ViewRow& row : rows) {
            id_width = std::max(id_width, digits(row.id) + 1);
        }

        Elements lines;
        lines.reserve(rows.size());
        for (std::size_t i = 0; i < rows.size(); ++i) {
            lines.push_back(render_row(model, rows[i], i == model.cursor(), id_width));
        }
        return vbox(std::move(lines)) | vscroll_indicator | yframe | flex;
    }
}