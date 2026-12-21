#pragma once

#include <hollow/sdk/import.hpp>

#include <filesystem>
#include <memory>
#include <vector>

struct sqlite3;

namespace hollow {

struct project_info_t {
    std::string name;
    std::string created_utc;
    std::int64_t report_count;
};

class c_report_store {
public:
    enum class access_mode { read_only, read_write };

    [[nodiscard]] static std::expected<c_report_store, std::string> open(
        const std::filesystem::path& path, access_mode mode = access_mode::read_write);

    [[nodiscard]] static std::expected<void, std::string> validate_project_name(std::string_view name);
    [[nodiscard]] std::expected<void, std::string> initialize_project(std::string_view name);
    [[nodiscard]] std::expected<project_info_t, std::string> project_info() const;

    [[nodiscard]] std::expected<void, std::string> save(
        std::string_view name, const report_t& report);
    [[nodiscard]] import_result load(std::string_view name) const;
    [[nodiscard]] std::expected<std::vector<std::string>, std::string> names() const;

private:
    using connection = std::unique_ptr<sqlite3, int (*)(sqlite3*)>;
    explicit c_report_store(connection database);

    connection database_;
};

}
