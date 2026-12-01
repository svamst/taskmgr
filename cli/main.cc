#include "cli.h"
#include "context.h"
#include "output.h"

#include <taskmgr/datetime.h>
#include <taskmgr/paths.h>
#include <taskmgr/storage.h>

#include <exception>
#include <iostream>

#include <unistd.h>

int main(int argc, char** argv) {
    std::ios::sync_with_stdio(false);

    try {
        const auto path = taskmgr::database_path();
        taskmgr::Storage db = taskmgr::Storage::open(path);

        taskmgr::cli::Context ctx{
            .db = db,
            .in = std::cin,
            .out = std::cout,
            .err = std::cerr,
            .interactive = isatty(STDIN_FILENO) == 1,
            .color = taskmgr::cli::color_wanted(),
            .terminal = isatty(STDIN_FILENO) == 1 && isatty(STDOUT_FILENO) == 1,
            .db_path = path,
            .now = taskmgr::now(),
        };
        return taskmgr::cli::run(argc, argv, ctx);
    } catch (const std::exception& e) {
        std::cerr << "taskmgr: " << e.what() << '\n';
        return taskmgr::cli::exit_error;
    }
}