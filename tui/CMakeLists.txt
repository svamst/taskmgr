include(FetchContent)

set(FTXUI_ENABLE_INSTALL OFF)
set(FTXUI_BUILD_EXAMPLES OFF)
set(FTXUI_BUILD_TESTS OFF)
set(FTXUI_BUILD_DOCS OFF)
set(FTXUI_QUIET ON)

FetchContent_Declare(ftxui
    GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI.git
    GIT_TAG v7.0.3
    GIT_SHALLOW TRUE
    SYSTEM
    FIND_PACKAGE_ARGS CONFIG)
FetchContent_MakeAvailable(ftxui)

add_library(taskmgr_tui STATIC
    app.cc
    keymap.cc
    model.cc
    watcher.cc
    views/calendar.cc
    views/chrome.cc
    views/list.cc)

add_library(taskmgr::tui ALIAS taskmgr_tui)

target_include_directories(taskmgr_tui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(taskmgr_tui
    PUBLIC
        taskmgr::core
    PRIVATE
        ftxui::component
        ftxui::dom
        ftxui::screen
        taskmgr_warnings)
