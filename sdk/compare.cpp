#include <hollow/sdk/compare.hpp>

namespace hollow {

diagnostic_groups compare_diagnostics(const report_t& baseline, const report_t& current) {
    diagnostic_groups groups;
    for (const auto& diagnostic : baseline.diagnostics)
        ++groups[diagnostic].baseline;
    for (const auto& diagnostic : current.diagnostics)
        ++groups[diagnostic].current;

    return groups;
}

std::expected<coverage_change_t, std::string> compare_coverage(
    const report_t& baseline, const report_t& current) {
    if (!baseline.coverage || !current.coverage)
        return std::unexpected("Both reports must contain line coverage");

    const auto [before, before_total] = *baseline.coverage;
    const auto [after, after_total] = *current.coverage;
    if (before > before_total || after > after_total)
        return std::unexpected("Covered line count exceeds total line count");

    const bool decreased = after < before;
    const auto difference = decreased ? before - after : after - before;
    coverage_change_t change{difference, decreased, std::nullopt};
    if (before_total && after_total)
        change.percentage_points = 100.0 * after / after_total - 100.0 * before / before_total;

    return change;
}

}
