#include <hollow/sdk/report_store.hpp>
#include <hollow/sdk/json.hpp>

#include <sqlite3.h>

#include <utility>

namespace hollow {
namespace {

using statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

std::expected<statement, std::string> prepare(sqlite3* db, const char* sql) {
    sqlite3_stmt* raw = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &raw, nullptr) != SQLITE_OK)
        return std::unexpected(sqlite3_errmsg(db));

    return statement{raw, sqlite3_finalize};
}

int bind_text(sqlite3_stmt* query, int index, std::string_view value) {
    return sqlite3_bind_text64(query, index, value.data(), value.size(), SQLITE_TRANSIENT, SQLITE_UTF8);
}

std::expected<std::string_view, std::string> read_text(sqlite3_stmt* query) {
    if (sqlite3_column_type(query, 0) != SQLITE_TEXT)
        return std::unexpected("Expected a text column in the report store");

    const auto* text = sqlite3_column_text(query, 0);
    if (!text)
        return std::unexpected(sqlite3_errmsg(sqlite3_db_handle(query)));

    const auto size = static_cast<std::size_t>(sqlite3_column_bytes(query, 0));
    return std::string_view{reinterpret_cast<const char*>(text), size};
}

}

c_report_store::c_report_store(connection database) : database_(std::move(database)) {}

std::expected<c_report_store, std::string> c_report_store::open(
    const std::filesystem::path& path, access_mode mode) {
    const auto filename = path.u8string();
    if (filename.empty() || filename.contains(u8'\0'))
        return std::unexpected("Invalid database path");

    sqlite3* raw = nullptr;
    const int flags = mode == access_mode::read_only
        ? SQLITE_OPEN_READONLY
        : SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE;
    const auto status = sqlite3_open_v2(
        reinterpret_cast<const char*>(filename.c_str()), &raw, flags, nullptr);
    connection db{raw, sqlite3_close_v2};
    if (status != SQLITE_OK)
        return std::unexpected(raw ? sqlite3_errmsg(raw) : sqlite3_errstr(status));

    if (mode == access_mode::read_only)
        return c_report_store{std::move(db)};

    constexpr auto schema = "CREATE TABLE IF NOT EXISTS hollow_reports ("
                            "name TEXT PRIMARY KEY NOT NULL, payload TEXT NOT NULL)";
    if (sqlite3_exec(raw, schema, nullptr, nullptr, nullptr) != SQLITE_OK)
        return std::unexpected(sqlite3_errmsg(raw));

    return c_report_store{std::move(db)};
}

std::expected<void, std::string> c_report_store::save(
    std::string_view name, const report_t& report) {
    if (name.empty() || name.contains('\0'))
        return std::unexpected("Invalid report name");

    const auto payload = export_json(report);
    if (!payload)
        return std::unexpected(payload.error());

    auto query = prepare(database_.get(), "INSERT INTO hollow_reports(name, payload) VALUES (?1, ?2)");
    if (!query)
        return std::unexpected(query.error());

    if (bind_text(query->get(), 1, name) != SQLITE_OK ||
        bind_text(query->get(), 2, *payload) != SQLITE_OK ||
        sqlite3_step(query->get()) != SQLITE_DONE)
        return std::unexpected(sqlite3_errmsg(database_.get()));

    return {};
}

import_result c_report_store::load(std::string_view name) const {
    auto query = prepare(database_.get(), "SELECT payload FROM hollow_reports WHERE name = ?1");
    if (!query)
        return std::unexpected(query.error());

    if (bind_text(query->get(), 1, name) != SQLITE_OK)
        return std::unexpected(sqlite3_errmsg(database_.get()));

    const auto status = sqlite3_step(query->get());
    if (status == SQLITE_DONE)
        return std::unexpected("Report not found");
    if (status != SQLITE_ROW)
        return std::unexpected(sqlite3_errmsg(database_.get()));

    const auto payload = read_text(query->get());
    if (!payload)
        return std::unexpected(payload.error());

    return read_json(std::as_bytes(std::span{*payload}));
}

std::expected<std::vector<std::string>, std::string> c_report_store::names() const {
    auto query = prepare(database_.get(), "SELECT name FROM hollow_reports ORDER BY name");
    if (!query)
        return std::unexpected(query.error());

    std::vector<std::string> result;
    for (;;) {
        const auto status = sqlite3_step(query->get());
        if (status == SQLITE_DONE)
            return result;
        if (status != SQLITE_ROW)
            return std::unexpected(sqlite3_errmsg(database_.get()));

        const auto name = read_text(query->get());
        if (!name)
            return std::unexpected(name.error());

        result.emplace_back(*name);
    }
}

}
