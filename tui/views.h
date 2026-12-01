#pragma once

#include "keymap.h"
#include "model.h"

#include <ftxui/dom/elements.hpp>

#include <string>

namespace taskmgr::tui {
    ftxui::Element render_tabs(const Model& model);

    ftxui::Element render_list(const Model& model);

    ftxui::Element render_calendar(const Model& model, int width);

    ftxui::Element render_main(const Model& model, int width);

    std::string key_hints(const Model& model);

    ftxui::Element render_help();
}