#pragma once

#include <taskmgr/task.h>

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace taskmgr {
    inline constexpr int max_categories = 64;

    struct Category {
        int bit = 0;
        std::string name;

        CategoryMask mask() const noexcept { return CategoryMask{1} << bit; }
    };

    std::span<const std::string_view> reserved_category_names();
    bool is_reserved_category_name(std::string_view name);

    std::optional<std::string> category_name_error(std::string_view name);

    class CategoryList {
    private:
        std::vector<Category> categories_;
    public:
        CategoryList() = default;
        explicit CategoryList(std::vector<Category> categories);

        const Category* find(std::string_view name) const;

        CategoryMask known_mask() const noexcept;

        std::vector<std::string> names_of(CategoryMask mask) const;

        CategoryMask mask_of(std::span<const std::string> names) const;

        std::optional<CategoryMask> parse(std::string_view text) const;

        auto begin() const noexcept { return categories_.begin(); }
        auto end() const noexcept { return categories_.end(); }
        std::size_t size() const noexcept { return categories_.size(); }
        bool empty() const noexcept { return categories_.empty(); }
    };
}