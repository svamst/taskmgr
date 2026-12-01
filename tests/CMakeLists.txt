include(FetchContent)

set(CMAKE_POLICY_VERSION_MINIMUM 4.5)

FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.4.11
    GIT_SHALLOW TRUE
    SYSTEM
    FIND_PACKAGE_ARGS)
FetchContent_MakeAvailable(doctest)

add_executable(taskmgr_tests
    main.cc
    test_categories.cc
    test_datetime.cc
    test_paths.cc
    test_storage.cc
    test_tree.cc
    test_cli.cc
)

find_package(SQLite3 REQUIRED)

target_link_libraries(taskmgr_tests
    PRIVATE
        taskmgr::core
        taskmgr::cli
        doctest::doctest
        SQLite3::SQLite3
        taskmgr_warnings)

add_test(NAME core COMMAND taskmgr_tests)
