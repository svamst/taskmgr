#include "sqlite.h"

#include <taskmgr/error.h>

namespace taskmgr::sqlite {

    void fail(sqlite3* db, std::string_view context) {
        std::string message{context};
        message += ": ";
        message += db != nullptr ? sqlite3_errmsg(db) : "out of memory";
        throw Error(message);
    }

    void exec(sqlite3* db, const char* sql) {
        char* error = nullptr;
        if (sqlite3_exec(db, sql, nullptr, nullptr, &error) != SQLITE_OK) {
            std::string message = "database error: ";
            message += error != nullptr ? error : "unknown error";
            sqlite3_free(error);
            throw Error(message);
        }
    }

    Statement::Statement(sqlite3* db, std::string_view sql) : db_(db) {
        sqlite3_stmt* raw = nullptr;
        const int rc = sqlite3_prepare_v2(db, sql.data(), static_cast<int>(sql.size()), &raw, nullptr);
        stmt_.reset(raw);
        if (rc != SQLITE_OK) {
            fail(db_, "cannot prepare query");
        }
    }

    Statement& Statement::bind_int64(int index, std::int64_t value) {
        if (sqlite3_bind_int64(stmt_.get(), index, value) != SQLITE_OK) {
            fail(db_, "cannot bind parameter");
        }
        return *this;
    }

    Statement& Statement::bind_text(int index, std::string_view value) {
        if (sqlite3_bind_text(stmt_.get(), index, value.data(), static_cast<int>(value.size()),
                            SQLITE_TRANSIENT) != SQLITE_OK) {
            fail(db_, "cannot bind parameter");
        }
        return *this;
    }

    Statement& Statement::bind_null(int index) {
        if (sqlite3_bind_null(stmt_.get(), index) != SQLITE_OK) {
            fail(db_, "cannot bind parameter");
        }
        return *this;
    }

    bool Statement::step() {
        switch (sqlite3_step(stmt_.get())) {
        case SQLITE_ROW:
            return true;
        case SQLITE_DONE:
            return false;
        default:
            fail(db_, "database error");
        }
    }

    void Statement::run() {
        while (step()) {
        }
    }

    std::int64_t Statement::column_int64(int column) const {
        return sqlite3_column_int64(stmt_.get(), column);
    }

    std::string Statement::column_text(int column) const {
        const auto* text = sqlite3_column_text(stmt_.get(), column);
        const int size = sqlite3_column_bytes(stmt_.get(), column);
        if (text == nullptr) {
            return {};
        }
        return {reinterpret_cast<const char*>(text), static_cast<std::size_t>(size)};
    }

    bool Statement::column_is_null(int column) const {
        return sqlite3_column_type(stmt_.get(), column) == SQLITE_NULL;
    }

    Transaction::Transaction(sqlite3* db) : db_(db) {
        exec(db_, "BEGIN IMMEDIATE");
    }

    Transaction::~Transaction() {
        if (!finished_) {
            sqlite3_exec(db_, "ROLLBACK", nullptr, nullptr, nullptr);
        }
    }

    void Transaction::commit() {
        exec(db_, "COMMIT");
        finished_ = true;
    }
}