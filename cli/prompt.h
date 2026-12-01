#pragma once

#include "context.h"

#include <taskmgr/categories.h>
#include <taskmgr/error.h>

#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace taskmgr::cli {
    class Cancelled : public Error {
    public:
        Cancelled() : Error("cancelled") {}
    };

    std::string_view trim(std::string_view text);

    std::string ask(Context& ctx, std::string_view question);

    template <class Parse>
    auto ask_until(Context& ctx, std::string_view question, std::string_view error,
                   Parse&& parse) {
        using Result = std::invoke_result_t<Parse&, std::string_view>;
        for (;;) {
            const std::string answer = ask(ctx, question);
            if (Result value = parse(std::string_view{answer})) {
                return std::move(*value);
            }
            ctx.err << error << '\n';
        }
    }
    bool confirm(Context& ctx, std::string_view question);

    std::optional<CategoryMask> parse_category_list(std::string_view text,
        const CategoryList& categories);

    std::string category_names(const CategoryList& categories);
}
