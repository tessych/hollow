#pragma once

#include <hollow/sdk/import.hpp>

namespace hollow {

[[nodiscard]] import_result read_sarif(std::span<const std::byte> data);
[[nodiscard]] std::expected<std::string, std::string> export_sarif(const report_t& report);

}
