#pragma once

#include <hollow/sdk/import.hpp>

namespace hollow {

[[nodiscard]] import_result read_json(std::span<const std::byte> data);
[[nodiscard]] std::expected<std::string, std::string> export_json(const report_t& report);

}
