#include <hollow/sdk/compare.hpp>

#include <iostream>

int main() {
    using hollow::diagnostic_t;
    using hollow::report_t;

    const diagnostic_t repeated{"warning", "main.cpp", 7};
    const diagnostic_t other_file{"warning", "other.cpp", 7};
    const diagnostic_t other_line{"warning", "main.cpp", 8};
    const diagnostic_t other_message{"error", "main.cpp", 7};
    const diagnostic_t unknown{"warning", std::nullopt, std::nullopt};
    const diagnostic_t empty_path{"warning", "", std::nullopt};

    if (!hollow::compare_diagnostics({}, {}).empty()) {
        std::cerr << "Unexpected groups for empty reports\n";
        return 1;
    }

    const report_t baseline{std::nullopt, {repeated, unknown, other_file, repeated}};
    const report_t current{std::nullopt, {other_line, repeated, unknown, other_message, empty_path}};
    const auto groups = hollow::compare_diagnostics(baseline, current);
    if (groups.size() != 6) {
        std::cerr << "Distinct diagnostics were merged\n";
        return 1;
    }

    const auto matches = [&groups](const diagnostic_t& key, std::size_t before, std::size_t after) {
        const auto it = groups.find(key);
        return it != groups.end() && it->second.baseline == before && it->second.current == after;
    };

    if (!matches(repeated, 2, 1) || !matches(unknown, 1, 1) || !matches(other_file, 1, 0) ||
        !matches(other_line, 0, 1) || !matches(other_message, 0, 1) || !matches(empty_path, 0, 1)) {
        std::cerr << "Unexpected occurrence counts\n";
        return 1;
    }

    const auto single = hollow::compare_diagnostics({}, baseline);
    if (single.size() != 3 || single.at(repeated).current != 2 || single.at(repeated).baseline != 0) {
        std::cerr << "Incorrect grouping of a single report\n";
        return 1;
    }
}
