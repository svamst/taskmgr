#pragma once

#include <sqlite3.h>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace taskmgr::sqlite {
    [[noreturn]] void fail(sqlite3* db, std::string_view context);

    void exec(sqlite3* db, const char* sql);

    class Statement {
    private:
        struct Finalizer {
            void operator()(sqlite3_stmt* stmt) const noexcept { sqlite3_finalize(stmt); }
        };

        sqlite3* db_;
        std::unique_ptr<sqlite3_stmt, Finalizer> stmt_;
    public:
        Statement(sqlite3* db, std::string_view sql);

        Statement& bind_int64(int index, std::int64_t value);
        Statement& bind_text(int index, std::string_view value);
        Statement& bind_null(int index);

        bool step();
        void run();

        std::int64_t column_int64(int column) const;
        std::string column_text(int column) const;
        bool column_is_null(int column) const;
    };

    class Transaction {
    private:
        sqlite3* db_;
        bool finished_ = false;
    public:
        explicit Transaction(sqlite3* db);
        ~Transaction();

        Transaction(const Transaction&) = delete;
        Transaction& operator=(const Transaction&) = delete;

        void commit();
    };
}