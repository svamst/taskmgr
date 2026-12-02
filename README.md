# taskmgr

![taskmgr WIP status](docs/wip_2.png)

Minimalistic task manager for the terminal. A quick CLI for adding things on the fly,
and a full-screen TUI with a task tree, tabs and a calendar.

Written in C++26 on top of SQLite and [FTXUI](https://github.com/ArthurSonzogni/FTXUI).

> **Status: early alpha (0.1.0).** It works, but commands, key
> bindings and the database format may still change between versions.

![taskmgr TUI](docs/screenshot.png)

## Features

- **Tasks with deadlines.** Date and time in `dd.mm.yy HH:MM`; time defaults to 23:59.
- **Milestones.** A task without a deadline: a goal you want to reach eventually.
- **Groups.** Any task can have subtasks; a group is done when all its subtasks are done,
  and shows its progress as `[2/3]`.
- **Categories.** Your own tags (`study`, `dev`, `projects`, ...) that become command-line
  flags: `taskmgr add "contest" --study` (TUI keybind will be added soon).
- **CLI** for quick input and scripts: no prompts when everything is given as flags,
  clear errors instead of hanging when stdin is not a terminal.
- **TUI** with vim-style keys: tabs per category, folding, search, week and month calendar.
- **Live updates.** The TUI notices changes made from another terminal and redraws at once.
- Overdue deadlines are red, today's are yellow (respects [`NO_COLOR`](https://no-color.org)).

## Requirements

- Linux
- A C++26 compiler (tested with GCC 16+ and Clang 23)
- CMake 4.5 or newer
- SQLite 3

[CLI11](https://github.com/CLIUtils/CLI11) and FTXUI are used from the system if
installed, otherwise CMake downloads them automatically during the build.

On Arch Linux:

```sh
sudo pacman -S --needed base-devel cmake sqlite cli11
```

## Building and installing

```sh
git clone https://github.com/svamst/taskmgr.git
cd taskmgr
cmake -B build -DCMAKE_BUILD_TYPE=Release -DTASKMGR_BUILD_TESTS=OFF
cmake --build build
sudo cmake --install build      # installs /usr/local/bin/taskmgr
```

To uninstall:

```sh
sudo xargs rm < build/install_manifest.txt
```

## Quick start

```sh
taskmgr cat add study dev projects              # create categories first

taskmgr add "contest c++" --study               # asks for date and time
taskmgr add "lab report" --study -d "03.12.26"  # no questions, due 23:59
taskmgr add "learn rust" --dev --milestone      # no deadline
taskmgr add                                     # asks for everything

taskmgr ls                                      # tree of open tasks
taskmgr done 2
taskmgr                                         # open the TUI
```

## CLI

| Command | What it does |
|---|---|
| `taskmgr` | Opens the TUI (prints help if not run in a terminal) |
| `taskmgr add [title] [--<category>...] [-d DATE] [-m]` | Adds a task. Without `-d`/`-m` asks for the date and time |
| `taskmgr ls [-a] [-m] [--<category>...]` | Shows tasks as a tree: `-a` with completed, `-m` milestones only |
| `taskmgr done <id>... [-u]` | Marks tasks as done; `-u` undoes it |
| `taskmgr edit <id> [-t TITLE] [-d DATE] [-m] [--<category>...] [--no-categories]` | Changes a task; without flags asks for each field |
| `taskmgr rm <id>... [-y]` | Deletes tasks with their subtasks; asks before deleting subtasks unless `-y` |
| `taskmgr cat ls [--plain]` | Lists categories with the number of open tasks |
| `taskmgr cat add <name>...` | Creates categories |
| `taskmgr cat rename <old> <new>` | Renames a category; tasks keep it |
| `taskmgr cat rm <name>...` | Deletes categories; tasks stay, just without them |

- **Dates:** `dd.mm.yy` or `"dd.mm.yy HH:MM"` (24-hour). A date without time means 23:59.
- **Category names:** 2–32 characters, `a-z`, `0-9` and `-`. Names of built-in options
  (`due`, `milestone`, `title`, `help`, ...) are reserved.
- **Subtasks** are created in the TUI (`N`).
- **Exit codes:** `0` success, `1` error or cancelled input, `2` wrong arguments.

Run `taskmgr <command> --help` for details. Category flags are listed there too.

## TUI

Run `taskmgr` without arguments. Tabs at the top: all tasks, one tab per category, milestones.

| Key | Action |
|---|---|
| `j` / `k` | Move down / up (calendar: next / previous week) |
| `gg` / `G` | First / last task |
| `h` / `l`, `1`–`9` | Previous / next tab, or tab by number (calendar: previous / next day) |
| `Tab` | Mark a task done / not done; fold or unfold a group |
| `n` / `N` | New task next to the selected one / new subtask inside it |
| `r` | Rename |
| `t` | Change the deadline (empty: make it a milestone) |
| `c` | Change categories |
| `dd` | Delete (asks if the task has subtasks) |
| `w` / `m` | Week / month calendar |
| `Enter` | In the calendar: jump to the tasks of the selected day |
| `Esc` | Back to the list; clear the search |
| `/` | Search by title (case-insensitive) |
| `?` | Help |
| `q` | Quit |

A task you have just marked as done stays on screen (dimmed) until you switch tabs,
so a second `Tab` undoes an accidental mark.

## Data

Tasks live in a single SQLite file:

```
$XDG_DATA_HOME/taskmgr/tasks.db     (default: ~/.local/share/taskmgr/tasks.db)
```

Set `TASKMGR_DB` to use another file, e.g. to try things out without touching your real list:

```sh
TASKMGR_DB=/tmp/test.db taskmgr
```

## Development

A plain configure gives a **Debug** build with AddressSanitizer and UBSan enabled,
plus the unit tests:

```sh
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Useful options: `-DTASKMGR_SANITIZE=OFF`, `-DTASKMGR_WERROR=ON`, `-DTASKMGR_BUILD_TESTS=OFF`.
Tests use [doctest](https://github.com/doctest/doctest) (system package or downloaded automatically).

Project layout:

```
core/    library: tasks, categories, task tree, dates, SQLite storage
cli/     the taskmgr executable: argument parsing and commands
tui/     the full-screen interface (FTXUI)
tests/   unit tests for all of the above
```

## Roadmap

- [x] Core: storage with migrations, categories, task tree
- [x] CLI
- [x] TUI with calendar
- [ ] Desktop widget for i3: sits on the wallpaper below all windows on every workspace,
      controlled through an i3 binding mode
- [ ] Deadline notifications
- [ ] AUR package, CI
- [ ] Getting rid of AIslop 

## License

[MIT](LICENSE)
