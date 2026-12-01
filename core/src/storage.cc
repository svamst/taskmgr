#include "sqlite.h"

#include <taskmgr/error.h>
#include <taskmgr/storage.h>

#include <array>
#include <bitset>
#include <string>
#include <utility>

namespace fs = std::filesystem;

namespace taskmgr {
        namespace {
        constexpr std::array migrations = {
            R"sql(
                CREATE TABLE categories (
                    bit  INTEGER PRIMARY KEY CHECK (bit BETWEEN 0 AND 63),
                    name TEXT    NOT NULL UNIQUE
                );

                CREATE TABLE tasks (
                    id         INTEGER PRIMARY KEY,
                    parent_id  INTEGER REFERENCES tasks(id) ON DELETE CASCADE,
                    title      TEXT    NOT NULL CHECK (length(trim(title)) > 0),
                    categories INTEGER NOT NULL DEFAULT 0,
                    due        INTEGER,
                    done       INTEGER NOT NULL DEFAULT 0 CHECK (done IN (0, 1)),
                    position   INTEGER NOT NULL DEFAULT 0
                );

                CREATE INDEX tasks_parent ON tasks(parent_id);
                CREATE INDEX tasks_due ON tasks(due) WHERE due IS NOT NULL;
            )sql",
        };

        constexpr std::string_view task_columns = "id, parent_id, title, categories, due, done, position";

        std::int64_t to_db(CategoryMask mask) {
            return static_cast<std::int64_t>(mask);
        }
        CategoryMask mask_from_db(std::int64_t value) {
            return static_cast<CategoryMask>(value);
        }

        std::int64_t to_db(TimePoint tp) {
            return tp.time_since_epoch().count();
        }
        TimePoint time_from_db(std::int64_t value) {
            return TimePoint{std::chrono::seconds{value}};
        }

        Task read_task(const sqlite::Statement& st) {
            Task t;
            t.id = st.column_int64(0);
            if (!st.column_is_null(1)) {
                t.parent_id = st.column_int64(1);
            }
            t.title = st.column_text(2);
            t.categories = mask_from_db(st.column_int64(3));
            if (!st.column_is_null(4)) {
                t.due = time_from_db(st.column_int64(4));
            }
            t.done = st.column_int64(5) != 0;
            t.position = st.column_int64(6);
            return t;
        }

        std::string normalize_title(std::string_view title) {
            constexpr std::string_view spaces = " \t";
            const auto first = title.find_first_not_of(spaces);
            if (first == std::string_view::npos) {
                throw Error("task title must not be empty");
            }
            const auto last = title.find_last_not_of(spaces);
            std::string result{title.substr(first, last - first + 1)};
            if (result.find_first_of("\r\n") != std::string::npos) {
                throw Error("task title must be a single line");
            }
            return result;
        }

        std::string task_ref(TaskId id) {
            return "#" + std::to_string(id);
        }

        [[noreturn]] void no_such_task(TaskId id) {
            throw Error("no task " + task_ref(id));
        }

        void require_changed(sqlite3* db, TaskId id) {
            if (sqlite3_changes(db) == 0) {
                no_such_task(id);
            }
        }

        void require_valid_category_name(std::string_view name) {
            if (auto error = category_name_error(name)) {
                throw Error(*error);
            }
        }
    }

    void Storage::Closer::operator()(sqlite3* db) const noexcept {
        sqlite3_close_v2(db);
    }

    Storage::Storage(std::unique_ptr<sqlite3, Closer> db) : db_(std::move(db)) {}
    Storage::Storage(Storage&&) noexcept = default;
    Storage& Storage::operator=(Storage&&) noexcept = default;
    Storage::~Storage() = default;

    Storage Storage::open(const fs::path& path) {
        if (path.has_parent_path()) {
            fs::create_directories(path.parent_path());
        }
        sqlite3* raw = nullptr;
        const int rc =
            sqlite3_open_v2(path.c_str(), &raw, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
        std::unique_ptr<sqlite3, Closer> db{raw};
        if (rc != SQLITE_OK) {
            sqlite::fail(db.get(), "cannot open database '" + path.string() + "'");
        }
        Storage storage{std::move(db)};
        storage.configure(/*wal=*/true);
        storage.migrate();
        return storage;
    }

    Storage Storage::open_in_memory() {
        sqlite3* raw = nullptr;
        const int rc = sqlite3_open(":memory:", &raw);
        std::unique_ptr<sqlite3, Closer> db{raw};
        if (rc != SQLITE_OK) {
            sqlite::fail(db.get(), "cannot open in-memory database");
        }
        Storage storage{std::move(db)};
        storage.configure(/*wal=*/false);
        storage.migrate();
        return storage;
    }

    void Storage::configure(bool wal) {
        sqlite::exec(db_.get(), "PRAGMA foreign_keys = ON");
        sqlite3_busy_timeout(db_.get(), 2000);
        if (wal) {
            sqlite::exec(db_.get(), "PRAGMA journal_mode = WAL");
            sqlite::exec(db_.get(), "PRAGMA synchronous = NORMAL");
        }
    }

    int Storage::schema_version() const {
        sqlite::Statement st{db_.get(), "PRAGMA user_version"};
        st.step();
        return static_cast<int>(st.column_int64(0));
    }

    void Storage::migrate() {
        const auto current = static_cast<std::size_t>(schema_version());
        if (current > migrations.size()) {
            throw Error("database schema v" + std::to_string(current) +
                        " is newer than this taskmgr supports (v" + std::to_string(migrations.size()) +
                        "); please update taskmgr");
        }
        for (std::size_t version = current; version < migrations.size(); ++version) {
            sqlite::Transaction tx{db_.get()};
            sqlite::exec(db_.get(), migrations[version]);
            const std::string bump = "PRAGMA user_version = " + std::to_string(version + 1);
            sqlite::exec(db_.get(), bump.c_str());
            tx.commit();
        }
    }

    CategoryList Storage::categories() const {
        sqlite::Statement st{db_.get(), "SELECT bit, name FROM categories ORDER BY bit"};
        std::vector<Category> result;
        while (st.step()) {
            result.push_back({static_cast<int>(st.column_int64(0)), st.column_text(1)});
        }
        return CategoryList{std::move(result)};
    }

    Category Storage::add_category(std::string_view name) {
        require_valid_category_name(name);
        sqlite::Transaction tx{db_.get()};

        const CategoryList existing = categories();
        if (existing.find(name) != nullptr) {
            throw Error("category '" + std::string{name} + "' already exists");
        }

        const std::bitset<max_categories> used{existing.known_mask()};
        int bit = 0;
        while (bit < max_categories && used.test(static_cast<std::size_t>(bit))) {
            ++bit;
        }
        if (bit == max_categories) {
            throw Error("too many categories (maximum is " + std::to_string(max_categories) + ")");
        }

        sqlite::Statement st{db_.get(), "INSERT INTO categories (bit, name) VALUES (?1, ?2)"};
        st.bind_int64(1, bit).bind_text(2, name).run();
        tx.commit();
        return {bit, std::string{name}};
    }

    void Storage::rename_category(std::string_view old_name, std::string_view new_name) {
        require_valid_category_name(new_name);
        sqlite::Transaction tx{db_.get()};

        const CategoryList existing = categories();
        if (existing.find(old_name) == nullptr) {
            throw Error("unknown category '" + std::string{old_name} + "'");
        }
        if (existing.find(new_name) != nullptr) {
            throw Error("category '" + std::string{new_name} + "' already exists");
        }

        sqlite::Statement st{db_.get(), "UPDATE categories SET name = ?2 WHERE name = ?1"};
        st.bind_text(1, old_name).bind_text(2, new_name).run();
        tx.commit();
    }

    void Storage::remove_category(std::string_view name) {
        sqlite::Transaction tx{db_.get()};

        const CategoryList existing = categories();
        const Category* category = existing.find(name);
        if (category == nullptr) {
            throw Error("unknown category '" + std::string{name} + "'");
        }

        sqlite::Statement clear{db_.get(), "UPDATE tasks SET categories = categories & ?1"};
        clear.bind_int64(1, to_db(~category->mask())).run();

        sqlite::Statement del{db_.get(), "DELETE FROM categories WHERE bit = ?1"};
        del.bind_int64(1, category->bit).run();
        tx.commit();
    }

    void Storage::require_known_categories(CategoryMask mask) const {
        const CategoryMask unknown = mask & ~categories().known_mask();
        if (unknown != 0) {
            throw Error("task refers to categories that do not exist");
        }
    }

    TaskId Storage::add(const NewTask& task) {
        const std::string title = normalize_title(task.title);
        sqlite::Transaction tx{db_.get()};

        CategoryMask categories = task.categories.value_or(0);
        if (task.parent_id) {
            const auto parent = get(*task.parent_id);
            if (!parent) {
                no_such_task(*task.parent_id);
            }
            if (!task.categories) {
                categories = parent->categories;
            }
            sqlite::Statement reset{db_.get(), "UPDATE tasks SET done = 0 WHERE id = ?1"};
            reset.bind_int64(1, *task.parent_id).run();
        }
        require_known_categories(categories);

        sqlite::Statement pos{db_.get(),
                            "SELECT COALESCE(MAX(position) + 1, 0) FROM tasks WHERE parent_id IS ?1"};
        if (task.parent_id) {
            pos.bind_int64(1, *task.parent_id);
        } else {
            pos.bind_null(1);
        }
        pos.step();
        const std::int64_t position = pos.column_int64(0);

        sqlite::Statement insert{db_.get(),
                                "INSERT INTO tasks (parent_id, title, categories, due, position) "
                                "VALUES (?1, ?2, ?3, ?4, ?5)"};
        if (task.parent_id) {
            insert.bind_int64(1, *task.parent_id);
        } else {
            insert.bind_null(1);
        }
        insert.bind_text(2, title).bind_int64(3, to_db(categories));
        if (task.due) {
            insert.bind_int64(4, to_db(*task.due));
        } else {
            insert.bind_null(4);
        }
        insert.bind_int64(5, position).run();

        const TaskId id = sqlite3_last_insert_rowid(db_.get());
        tx.commit();
        return id;
    }

    std::optional<Task> Storage::get(TaskId id) const {
        sqlite::Statement st{db_.get(),
                            "SELECT " + std::string{task_columns} + " FROM tasks WHERE id = ?1"};
        st.bind_int64(1, id);
        if (!st.step()) {
            return std::nullopt;
        }
        return read_task(st);
    }

    std::vector<Task> Storage::all() const {
        sqlite::Statement st{db_.get(), "SELECT " + std::string{task_columns} +
                                            " FROM tasks ORDER BY position, id"};
        std::vector<Task> result;
        while (st.step()) {
            result.push_back(read_task(st));
        }
        return result;
    }

    void Storage::update(TaskId id, const TaskPatch& patch) {
        std::optional<std::string> title;
        if (patch.title) {
            title = normalize_title(*patch.title);
        }

        sqlite::Transaction tx{db_.get()};

        sqlite::Statement exists{db_.get(), "SELECT EXISTS (SELECT 1 FROM tasks WHERE id = ?1)"};
        exists.bind_int64(1, id).step();
        if (exists.column_int64(0) == 0) {
            no_such_task(id);
        }

        if (title) {
            sqlite::Statement st{db_.get(), "UPDATE tasks SET title = ?2 WHERE id = ?1"};
            st.bind_int64(1, id).bind_text(2, *title).run();
        }
        if (patch.due) {
            sqlite::Statement st{db_.get(), "UPDATE tasks SET due = ?2 WHERE id = ?1"};
            st.bind_int64(1, id);
            if (*patch.due) {
                st.bind_int64(2, to_db(**patch.due));
            } else {
                st.bind_null(2);
            }
            st.run();
        }
        if (patch.categories) {
            require_known_categories(*patch.categories);
            sqlite::Statement st{db_.get(), "UPDATE tasks SET categories = ?2 WHERE id = ?1"};
            st.bind_int64(1, id).bind_int64(2, to_db(*patch.categories)).run();
        }
        tx.commit();
    }

    void Storage::rename(TaskId id, std::string_view title) {
        TaskPatch patch;
        patch.title = std::string{title};
        update(id, patch);
    }

    void Storage::set_due(TaskId id, std::optional<TimePoint> due) {
        TaskPatch patch;
        patch.due = due;
        update(id, patch);
    }

    void Storage::set_categories(TaskId id, CategoryMask categories) {
        TaskPatch patch;
        patch.categories = categories;
        update(id, patch);
    }

    bool Storage::has_children(TaskId id) const {
        sqlite::Statement st{db_.get(), "SELECT EXISTS (SELECT 1 FROM tasks WHERE parent_id = ?1)"};
        st.bind_int64(1, id).step();
        return st.column_int64(0) != 0;
    }

    void Storage::set_done(TaskId id, bool done) {
        sqlite::Transaction tx{db_.get()};
        if (has_children(id)) {
            throw Error("task " + task_ref(id) +
                        " is a group: it is done when all its subtasks are done");
        }
        sqlite::Statement st{db_.get(), "UPDATE tasks SET done = ?2 WHERE id = ?1"};
        st.bind_int64(1, id).bind_int64(2, done ? 1 : 0).run();
        require_changed(db_.get(), id);
        tx.commit();
    }

    void Storage::remove(TaskId id) {
        sqlite::Statement st{db_.get(), "DELETE FROM tasks WHERE id = ?1"};
        st.bind_int64(1, id).run();
        require_changed(db_.get(), id);
    }

}