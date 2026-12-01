#pragma once

#include <taskmgr/categories.h>
#include <taskmgr/task.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

struct sqlite3;

namespace taskmgr {
    class Storage {
    private:
        struct Closer {
            void operator()(sqlite3* db) const noexcept;
        };

        explicit Storage(std::unique_ptr<sqlite3, Closer> db);

        void configure(bool wal);
        void migrate();
        void require_known_categories(CategoryMask mask) const;
        bool has_children(TaskId id) const;

        std::unique_ptr<sqlite3, Closer> db_;
    public:
        static Storage open(const std::filesystem::path& path);

        static Storage open_in_memory();

        Storage(Storage&&) noexcept;
        Storage& operator=(Storage&&) noexcept;
        Storage(const Storage&) = delete;
        Storage& operator=(const Storage&) = delete;
        ~Storage();

        int schema_version() const;

        CategoryList categories() const;

        Category add_category(std::string_view name);

        void rename_category(std::string_view old_name, std::string_view new_name);

        void remove_category(std::string_view name);

        TaskId add(const NewTask& task);

        std::optional<Task> get(TaskId id) const;
        std::vector<Task> all() const;

        void update(TaskId id, const TaskPatch& patch);

        void rename(TaskId id, std::string_view title);
        void set_due(TaskId id, std::optional<TimePoint> due);
        void set_categories(TaskId id, CategoryMask categories);

        void set_done(TaskId id, bool done);

        void remove(TaskId id);
    };
}
