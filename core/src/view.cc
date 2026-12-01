#include <taskmgr/view.h>

#include <algorithm>
#include <string>

namespace taskmgr {
    namespace {
        char32_t fold(char32_t c) {
            if (c >= U'A' && c <= U'Z') {
                return static_cast<char32_t>(c + (U'a' - U'A'));
            }
            if (c >= U'А' && c <= U'Я') {
                return static_cast<char32_t>(c + (U'а' - U'А'));
            }
            if (c == U'Ё') {
                return U'ё';
            }
            return c;
        }

        std::u32string fold_utf8(std::string_view text) {
            std::u32string result;
            result.reserve(text.size());

            std::size_t i = 0;
            while (i < text.size()) {
                const auto lead = static_cast<unsigned char>(text[i]);

                std::size_t length = 0;
                char32_t c = 0;
                if (lead < 0x80) {
                    length = 1;
                    c = lead;
                } else if ((lead >> 5) == 0b110) {
                    length = 2;
                    c = lead & 0x1Fu;
                } else if ((lead >> 4) == 0b1110) {
                    length = 3;
                    c = lead & 0x0Fu;
                } else if ((lead >> 3) == 0b11110) {
                    length = 4;
                    c = lead & 0x07u;
                } else {
                    result.push_back(U'�');
                    ++i;
                    continue;
                }

                bool valid = i + length <= text.size();
                for (std::size_t k = 1; valid && k < length; ++k) {
                    const auto next = static_cast<unsigned char>(text[i + k]);
                    valid = (next >> 6) == 0b10;
                    c = (c << 6) | (next & 0x3Fu);
                }
                if (!valid) {
                    result.push_back(U'�');
                    ++i;
                    continue;
                }

                result.push_back(fold(c));
                i += length;
            }
            return result;
        }

        class Collector {
        private:
            const TaskTree& tree_;
            const ViewFilter& filter_;
            const std::unordered_set<TaskId>& collapsed_;
            std::u32string query_;
            std::vector<ViewRow>& rows_;

            bool pinned(TaskId id) const {
                return filter_.pinned != nullptr && filter_.pinned->contains(id);
            }

            bool any_pinned() const { return filter_.pinned != nullptr && !filter_.pinned->empty(); }

            bool matches(const Task& task) const {
                if (filter_.milestones_only && !task.is_milestone()) {
                    return false;
                }
                if (filter_.categories != 0 && (task.categories & filter_.categories) == 0) {
                    return false;
                }
                if (!query_.empty() && fold_utf8(task.title).find(query_) == std::u32string::npos) {
                    return false;
                }
                return true;
            }

        public:
            Collector(const TaskTree& tree, const ViewFilter& filter,
                      const std::unordered_set<TaskId>& collapsed, std::vector<ViewRow>& rows)
                : tree_(tree), filter_(filter), collapsed_(collapsed),
                  query_(fold_utf8(filter.text)), rows_(rows) {}

            bool collect(TaskId id, int depth, bool inside_match) {
                const bool hidden_done =
                    !filter_.show_done && tree_.is_done(id) && !pinned(id);
                if (hidden_done && !any_pinned()) {
                    return false;
                }

                const bool match = !hidden_done && (inside_match || matches(*tree_.find(id)));

                const std::size_t position = rows_.size();
                rows_.push_back({id, depth, !match});

                bool any_child = false;
                for (const TaskId child : tree_.children(id)) {
                    if (collect(child, depth + 1, match)) {
                        any_child = true;
                    }
                }

                if (!match && !any_child) {
                    rows_.resize(position);
                    return false;
                }
                if (query_.empty() && collapsed_.contains(id)) {
                    rows_.resize(position + 1);
                }
                return true;
            }
        };
    }

    std::vector<ViewRow> visible_rows(const TaskTree& tree, const ViewFilter& filter,
                                      const std::unordered_set<TaskId>& collapsed) {
        const auto sort_key = [&tree](TaskId id) {
            const auto nearest = tree.nearest_due(id);
            return nearest ? nearest : tree.find(id)->due;
        };
        std::vector<TaskId> roots = tree.roots();
        std::stable_sort(roots.begin(), roots.end(), [&sort_key](TaskId a, TaskId b) {
            const auto due_a = sort_key(a);
            const auto due_b = sort_key(b);
            if (due_a && due_b) {
                return *due_a < *due_b;
            }
            return due_a.has_value() && !due_b.has_value();
        });

        std::vector<ViewRow> rows;
        rows.reserve(tree.size());
        Collector collector{tree, filter, collapsed, rows};
        for (const TaskId root : roots) {
            collector.collect(root, 0, false);
        }
        return rows;
    }

    bool contains_ignore_case(std::string_view text, std::string_view query) {
        if (query.empty()) {
            return true;
        }
        return fold_utf8(text).find(fold_utf8(query)) != std::u32string::npos;
    }
}