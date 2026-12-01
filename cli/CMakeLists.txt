include(FetchContent)
FetchContent_Declare(CLI11
    GIT_REPOSITORY https://github.com/CLIUtils/CLI11.git
    GIT_TAG v2.7.2
    GIT_SHALLOW TRUE
    SYSTEM
    FIND_PACKAGE_ARGS CONFIG)
FetchContent_MakeAvailable(CLI11)

add_library(taskmgr_cli STATIC
    cli.cc
    output.cc
    prompt.cc
    commands/add.cc
    commands/cat.cc
    commands/done.cc
    commands/edit.cc
    commands/ls.cc
    commands/rm.cc)

add_library(taskmgr::cli ALIAS taskmgr_cli)

target_include_directories(taskmgr_cli PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(taskmgr_cli
    PUBLIC
        taskmgr::core
    PRIVATE
        taskmgr::tui
        CLI11::CLI11
        taskmgr_warnings)

add_executable(taskmgr main.cc)

target_link_libraries(taskmgr
    PRIVATE
        taskmgr::cli
        taskmgr_warnings)

include(GNUInstallDirs)
install(TARGETS taskmgr RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})