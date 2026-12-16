#pragma once

#include <hollow/core/report.hpp>

#include <expected>
#include <string>

namespace hollow {

[[nodiscard]] std::expected<std::string, std::string> export_html(const report_t& report);

}
