find_package(SQLite3 REQUIRED)

configure_file(version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/taskmgr/version.h
    @ONLY)

add_library(taskmgr_core STATIC
    src/categories.cc
    src/datetime.cc
    src/paths.cc
    src/sqlite.cc
    src/storage.cc
    src/tree.cc
    src/view.cc)

add_library(taskmgr::core ALIAS taskmgr_core)

target_include_directories(taskmgr_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_BINARY_DIR}/generated
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_features(taskmgr_core PUBLIC cxx_std_20)

target_link_libraries(taskmgr_core
    PRIVATE
        SQLite3::SQLite3
        taskmgr_warnings)