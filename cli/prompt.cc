#include "prompt.h"

#include <istream>

namespace taskmgr::cli {
    std::string_view trim(std::string_view text) {
        constexpr std::string_view spaces = " \t\r\n";
        const auto first = text.find_first_not_of(spaces);
        if (first == std::string_view::npos) {
            return {};
        }
        const auto last = text.find_last_not_of(spaces);
        return text.substr(first, last - first + 1);
    }

    std::string ask(Context& ctx, std::string_view question) {
        if (!ctx.interactive) {
            throw Error("input required, but stdin is not a terminal");
        }

        ctx.err << question << std::flush;

        std::string line;
        if (!std::getline(ctx.in, line)) {
            ctx.err << '\n';
            throw Cancelled{};
        }
        return line;
    }

    bool confirm(Context& ctx, std::string_view question) {
        std::string answer;
        try {
            answer = ask(ctx, std::string{question} + " [y/N] ");
        } catch (const Cancelled&) {
            return false;
        }
        const std::string_view value = trim(answer);
        return value == "y" || value == "Y" || value == "yes";
    }

    std::optional<CategoryMask> parse_category_list(std::string_view text, 
                        const CategoryList& categories) {
        constexpr std::string_view separators = " \t,";
        CategoryMask mask = 0;

        while (true) {
            const auto start = text.find_first_not_of(separators);
            if (start == std::string_view::npos) {
                break;
            }
            text.remove_prefix(start);
            const auto end = text.find_first_of(separators);
            std::string_view word = text.substr(0, end);
            text.remove_prefix(word.size());

            if (word.starts_with("--")) {
                word.remove_prefix(2);
            }
            const Category* category = categories.find(word);
            if (category == nullptr) {
                return std::nullopt;
            }
            mask |= category->mask();
        }
        return mask;
    }

    std::string category_names(const CategoryList& categories) {
        std::string names;
        for (const Category& category : categories) {
            if (!names.empty()) {
                names += ", ";
            }
            names += category.name;
        }
        return names;
    }
}
