#include "../snapshot.h"
#include "../views.h"

#include <ftxui/dom/node.hpp>
#include <ftxui/screen/color.hpp>
#include <ftxui/screen/screen.hpp>

#include <string>

namespace taskmgr::tui {
    using namespace ftxui;

    Element render_tabs(const Model& model) {
        Elements tabs;
        const auto& all = model.tabs();
        for (std::size_t i = 0; i < all.size(); ++i) {
            std::string label = " ";
            if (i < 9) {
                label += std::to_string(i + 1) + ":";
            }
            label += all[i].title + " ";

            Element tab = text(label);
            if (i == model.tab_index()) {
                tab = tab | inverted | bold;
            } else {
                tab = tab | dim;
            }
            tabs.push_back(tab);
        }
        tabs.push_back(filler());

        if (model.mode() == Mode::week) {
            tabs.push_back(text("week ") | color(Color::Cyan));
        } else if (model.mode() == Mode::month) {
            tabs.push_back(text("month ") | color(Color::Cyan));
        }
        if (!model.search().empty()) {
            tabs.push_back(text("/" + model.search() + " ") | color(Color::Yellow));
        }
        return hbox(std::move(tabs));
    }

    Element render_main(const Model& model, int width) {
        Element body =
            model.mode() == Mode::list ? render_list(model) : render_calendar(model, width);
        return vbox({render_tabs(model), separator(), body | flex});
    }

    std::string key_hints(const Model& model) {
        if (model.mode() == Mode::list) {
            return "j/k move  h/l tabs  Tab done/fold  n/N new  r rename  t deadline  "
                   "c categories  dd delete  w/m calendar  / search  ? help  q quit";
        }
        return "h/l day  j/k week  Enter show day in list  w/m switch  Esc back  ? help";
    }

    Element render_help() {
        Elements lines;
        for (const Binding& binding : Keymap::bindings()) {
            if (binding.help.empty()) {
                continue;
            }
            lines.push_back(hbox({text(std::string{binding.keys}) | bold | color(Color::Cyan) |
                                      size(WIDTH, EQUAL, 9),
                                  text(std::string{binding.help})}));
        }
        lines.push_back(text("1-9      tab by number") | dim);
        lines.push_back(separator());
        lines.push_back(text("any key to close") | dim | center);
        return window(text(" keys ") | bold, vbox(std::move(lines)));
    }

    std::string snapshot(const Model& model, int width, int height) {
        auto screen = Screen::Create(Dimension::Fixed(width), Dimension::Fixed(height));
        Render(screen, render_main(model, width));
        return screen.ToString();
    }
}