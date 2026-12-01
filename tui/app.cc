#include <taskmgr/tui.h>

#include "keymap.h"
#include "model.h"
#include "views.h"
#include "watcher.h"

#include <ftxui/component/component.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/color.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace taskmgr::tui {
    namespace {
        using namespace ftxui;

        std::optional<std::string> key_name(const Event& event) {
            if (event == Event::Tab) {
                return "<Tab>";
            }
            if (event == Event::Escape) {
                return "<Esc>";
            }
            if (event == Event::Return) {
                return "<Enter>";
            }
            if (event == Event::ArrowDown) {
                return "<Down>";
            }
            if (event == Event::ArrowUp) {
                return "<Up>";
            }
            if (event == Event::ArrowLeft) {
                return "<Left>";
            }
            if (event == Event::ArrowRight) {
                return "<Right>";
            }
            if (event.is_character()) {
                return event.character();
            }
            return std::nullopt;
        }

        enum class Overlay : std::uint8_t {
            none,
            task_form,
            line,
            confirm,
            help,
            search,
        };

        struct Ui {
            Overlay overlay = Overlay::none;
            Request dialog = Request::none;

            TaskForm form;
            std::string line;
            std::string search;
            std::string error;

            int title_cursor = 0;
            int due_cursor = 0;
            int categories_cursor = 0;
            int line_cursor = 0;
            int search_cursor = 0;

            int active_input = 0;
            int form_field = 0;
        };

        constexpr int input_none = 0;
        constexpr int input_form = 1;
        constexpr int input_line = 2;
        constexpr int input_search = 3;

        InputOption single_line(int* cursor) {
            InputOption option;
            option.multiline = false;
            option.cursor_position = cursor;
            return option;
        }

        std::string dialog_title(Request dialog, const Model& model) {
            const Task* task = model.current();
            const std::string ref = task != nullptr ? " #" + std::to_string(task->id) : "";
            switch (dialog) {
            case Request::new_sibling:
                return "New task";
            case Request::new_child:
                return "New subtask of" + ref;
            case Request::rename:
                return "Rename" + ref;
            case Request::due:
                return "Deadline of" + ref;
            case Request::categories:
                return "Categories of" + ref;
            default:
                return {};
            }
        }

        std::string line_hint(Request dialog, const Model& model) {
            std::string names;
            for (const Category& category : model.categories()) {
                names += names.empty() ? category.name : " " + category.name;
            }
            switch (dialog) {
            case Request::due:
                return "dd.mm.yy [HH:MM], empty: no deadline (milestone)";
            case Request::categories:
                return names.empty() ? "no categories yet: taskmgr cat add <name>"
                                     : "space separated: " + names;
            default:
                return {};
            }
        }
    }

    int run(Storage& db, const std::filesystem::path& database) {
        Model model{db};
        model.reload();

        Keymap keymap;
        Ui ui;
        auto screen = ScreenInteractive::Fullscreen();

        Component title_input = Input(&ui.form.title, "title", single_line(&ui.title_cursor));
        Component due_input =
            Input(&ui.form.due, "dd.mm.yy [HH:MM], empty: milestone", single_line(&ui.due_cursor));
        Component categories_input = Input(&ui.form.categories, "study dev, empty: none",
                                           single_line(&ui.categories_cursor));
        const std::array<Component, 3> form_fields{title_input, due_input, categories_input};
        Component form = Container::Vertical({title_input, due_input, categories_input});

        Component line_input = Input(&ui.line, "", single_line(&ui.line_cursor));

        InputOption search_option = single_line(&ui.search_cursor);
        search_option.on_change = [&] { model.set_search(ui.search); };
        Component search_input = Input(&ui.search, "search", search_option);

        Component inputs = Container::Tab(
            {Renderer([] { return emptyElement(); }), form, line_input, search_input},
            &ui.active_input);

        const auto close_overlay = [&] {
            ui.overlay = Overlay::none;
            ui.dialog = Request::none;
            ui.error.clear();
            ui.active_input = input_none;
        };

        const auto open_line = [&](Request dialog, std::string value) {
            ui.overlay = Overlay::line;
            ui.dialog = dialog;
            ui.line = std::move(value);
            ui.line_cursor = static_cast<int>(ui.line.size());
            ui.active_input = input_line;
        };

        const auto open_form = [&](Request dialog) {
            ui.overlay = Overlay::task_form;
            ui.dialog = dialog;
            ui.form = model.new_task_form(dialog == Request::new_child);
            ui.title_cursor = 0;
            ui.due_cursor = 0;
            ui.categories_cursor = static_cast<int>(ui.form.categories.size());
            ui.form_field = 0;
            ui.active_input = input_form;
            title_input->TakeFocus();
        };

        const auto handle_request = [&](Request request) {
            switch (request) {
            case Request::none:
                break;
            case Request::quit:
                screen.Exit();
                break;
            case Request::help:
                ui.overlay = Overlay::help;
                break;
            case Request::search:
                ui.overlay = Overlay::search;
                ui.search = model.search();
                ui.search_cursor = static_cast<int>(ui.search.size());
                ui.active_input = input_search;
                break;
            case Request::new_sibling:
            case Request::new_child:
                open_form(request);
                break;
            case Request::rename:
                open_line(request, model.rename_value());
                break;
            case Request::due:
                open_line(request, model.due_value());
                break;
            case Request::categories:
                open_line(request, model.categories_value());
                break;
            case Request::confirm_remove:
                ui.overlay = Overlay::confirm;
                break;
            }
        };

        const auto submit = [&] {
            std::optional<std::string> error;
            switch (ui.dialog) {
            case Request::new_sibling:
            case Request::new_child:
                error = model.submit_new(ui.form, ui.dialog == Request::new_child);
                break;
            case Request::rename:
                error = model.submit_rename(ui.line);
                break;
            case Request::due:
                error = model.submit_due(ui.line);
                break;
            case Request::categories:
                error = model.submit_categories(ui.line);
                break;
            default:
                break;
            }
            if (error) {
                ui.error = *error;
            } else {
                close_overlay();
            }
        };

        const auto status_line = [&]() -> Element {
            if (ui.overlay == Overlay::search) {
                return hbox({text("/") | bold, search_input->Render() | flex});
            }
            Element left = model.status().empty()
                               ? text(key_hints(model)) | dim
                               : text(model.status()) |
                                     color(model.status_is_error() ? Color::Red : Color::Green);
            return hbox({left | flex, text(keymap.pending()) | bold});
        };

        const auto dialog_window = [&]() -> Element {
            Elements lines;
            if (ui.overlay == Overlay::task_form) {
                lines.push_back(hbox({text("Title      "), title_input->Render() | flex}));
                lines.push_back(hbox({text("Deadline   "), due_input->Render() | flex}));
                lines.push_back(hbox({text("Categories "), categories_input->Render() | flex}));
                lines.push_back(text(line_hint(Request::categories, model)) | dim);
            } else {
                lines.push_back(line_input->Render());
                if (const std::string hint = line_hint(ui.dialog, model); !hint.empty()) {
                    lines.push_back(text(hint) | dim);
                }
            }
            if (!ui.error.empty()) {
                lines.push_back(text(ui.error) | color(Color::Red));
            }
            lines.push_back(separator());
            lines.push_back(text(ui.overlay == Overlay::task_form
                                     ? "Enter save  Tab next field  Esc cancel"
                                     : "Enter save  Esc cancel") |
                            dim);
            return window(text(" " + dialog_title(ui.dialog, model) + " ") | bold,
                          vbox(std::move(lines))) |
                   size(WIDTH, EQUAL, 64);
        };

        const auto confirm_window = [&]() -> Element {
            const std::size_t subtasks = model.pending_remove_subtasks();
            return window(text(" Delete ") | bold,
                          vbox({text("Delete this task and " + std::to_string(subtasks) +
                                     (subtasks == 1 ? " subtask?" : " subtasks?")),
                                text("y — delete, any other key — cancel") | dim}));
        };

        Component renderer = Renderer(inputs, [&] {
            Element main =
                vbox({render_main(model, screen.dimx()) | flex, separator(), status_line()});
            Element overlay;
            switch (ui.overlay) {
            case Overlay::task_form:
            case Overlay::line:
                overlay = dialog_window();
                break;
            case Overlay::confirm:
                overlay = confirm_window();
                break;
            case Overlay::help:
                overlay = render_help();
                break;
            case Overlay::none:
            case Overlay::search:
                return main;
            }
            return dbox({main, overlay | clear_under | center});
        });

        Component root = CatchEvent(renderer, [&](const Event& event) {
            if (event == Event::Custom) {
                model.reload();
                return true;
            }

            switch (ui.overlay) {
            case Overlay::none: {
                const auto key = key_name(event);
                if (!key) {
                    return false;
                }
                if (const auto command = keymap.feed(*key)) {
                    handle_request(model.apply(*command));
                }
                return true;
            }

            case Overlay::help:
                close_overlay();
                return true;

            case Overlay::confirm:
                model.confirm_remove(event == Event::Character('y'));
                close_overlay();
                return true;

            case Overlay::search:
                if (event == Event::Return) {
                    close_overlay();
                    return true;
                }
                if (event == Event::Escape) {
                    ui.search.clear();
                    model.set_search({});
                    close_overlay();
                    return true;
                }
                return false;

            case Overlay::task_form:
            case Overlay::line:
                if (event == Event::Escape) {
                    close_overlay();
                    return true;
                }
                if (event == Event::Return) {
                    submit();
                    return true;
                }
                if (ui.overlay == Overlay::task_form &&
                    (event == Event::Tab || event == Event::TabReverse ||
                     event == Event::ArrowDown || event == Event::ArrowUp)) {
                    const bool forward = event == Event::Tab || event == Event::ArrowDown;
                    ui.form_field = (ui.form_field + (forward ? 1 : 2)) % 3;
                    form_fields[static_cast<std::size_t>(ui.form_field)]->TakeFocus();
                    return true;
                }
                if (event == Event::Tab || event == Event::TabReverse) {
                    return true;
                }
                return false;
            }
            return false;
        });

        std::unique_ptr<Watcher> watcher;
        if (!database.empty()) {
            watcher = std::make_unique<Watcher>(database,
                                                [&screen] { screen.PostEvent(Event::Custom); });
        }

        screen.Loop(root);
        return 0;
    }
}