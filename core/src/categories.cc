#include <taskmgr/categories.h>
#include <taskmgr/error.h>

#include <algorithm>
#include <array>

namespace taskmgr {
    namespace {
        constexpr std::array<std::string_view, 15> reserved_names = {
            "all", "color", "config", "db", "done", "due", "help", "milestone",
            "no-categories", "no-color", "plain", "quiet", "title", "verbose", "version",
        };
        
        static_assert(std::is_sorted(reserved_names.begin(), reserved_names.end()),
            "reserved_names must stay sorted for binary_search");

        bool is_lower_latin(char c) {
            return c >= 'a' && c <= 'z';
        }

        bool is_digit(char c) {
            return c >= '0' && c <= '9';
        }
    }

    std::span<const std::string_view> reserved_category_names() {
        return reserved_names;
    }

    bool is_reserved_category_name(std::string_view name) {
        return std::binary_search(reserved_names.begin(), reserved_names.end(), name);
    }

    std::optional<std::string> category_name_error(std::string_view name) {
        if (name.size() < 2 || name.size() > 32) {
            return "category name must be from 2 to 32 characters long";
        }
        if (!is_lower_latin(name.front())) {
            return "category name must start with a letter a-z";
        }
        const bool valid_chars = std::all_of(name.begin(), name.end(), [](char c) {
            return is_lower_latin(c) || is_digit(c) || c == '-';
        });
        if (!valid_chars) {
            return "category name may contain only a-z, 0-9 and '-'";
        }
        if (name.back() == '-') {
            return "category name must not end with '-'";
        }
        if (is_reserved_category_name(name)) {
            return "'" + std::string{name} + "' is reserved by taskmgr options";
        }
        return std::nullopt;
    }

    CategoryList::CategoryList(std::vector<Category> categories) : categories_(std::move(categories)) {
        std::sort(categories_.begin(), categories_.end(),
                [](const Category& a, const Category& b) { return a.bit < b.bit; });
    }

    const Category* CategoryList::find(std::string_view name) const {
        const auto it = std::find_if(categories_.begin(), categories_.end(),
                                    [name](const Category& c) { return c.name == name; });
        return it == categories_.end() ? nullptr : &*it;
    }

    CategoryMask CategoryList::known_mask() const noexcept {
        CategoryMask mask = 0;
        for (const Category& c : categories_) {
            mask |= c.mask();
        }
        return mask;
    }

    std::vector<std::string> CategoryList::names_of(CategoryMask mask) const {
        std::vector<std::string> names;
        for (const Category& c : categories_) {
            if ((mask & c.mask()) != 0) {
                names.push_back(c.name);
            }
        }
        return names;
    }

    CategoryMask CategoryList::mask_of(std::span<const std::string> names) const {
        CategoryMask mask = 0;
        for (const std::string& name : names) {
            const Category* c = find(name);
            if (c == nullptr) {
                throw Error("unknown category '" + name + "'");
            }
            mask |= c->mask();
        }
        return mask;
    }

    std::optional<CategoryMask> CategoryList::parse(std::string_view text) const {
        constexpr std::string_view separators = " \t,";
        CategoryMask mask = 0;

        while (true) {
            const auto start = text.find_first_not_of(separators);
            if (start == std::string_view::npos) {
                break;
            }
            text.remove_prefix(start);
            std::string_view word = text.substr(0, text.find_first_of(separators));
            text.remove_prefix(word.size());

            if (word.starts_with("--")) {
                word.remove_prefix(2);
            }
            const Category* category = find(word);
            if (category == nullptr) {
                return std::nullopt;
            }
            mask |= category->mask();
        }
        return mask;
    }
}