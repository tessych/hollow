#pragma once

#include <hollow/core/report.hpp>

#include <expected>

namespace hollow {

struct coverage_change_t {
    std::uint64_t line_difference;
    bool decreased;
    std::optional<double> percentage_points;
};

[[nodiscard]] std::expected<coverage_change_t, std::string> compare_coverage(
    const report_t& baseline, const report_t& current);

}
