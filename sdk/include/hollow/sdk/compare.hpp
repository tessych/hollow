#pragma once

#include <hollow/core/report.hpp>

#include <expected>
#include <map>

namespace hollow {

struct diagnostic_counts_t {
    std::size_t baseline{};
    std::size_t current{};
};

using diagnostic_groups = std::map<diagnostic_t, diagnostic_counts_t>;

[[nodiscard]] diagnostic_groups compare_diagnostics(const report_t& baseline, const report_t& current);

struct coverage_change_t {
    std::uint64_t line_difference;
    bool decreased;
    std::optional<double> percentage_points;
};

[[nodiscard]] std::expected<coverage_change_t, std::string> compare_coverage(
    const report_t& baseline, const report_t& current);

}
