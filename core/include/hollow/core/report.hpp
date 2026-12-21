#pragma once

#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace hollow {

struct coverage_t {
    std::uint64_t covered_lines;
    std::uint64_t total_lines;
};

struct diagnostic_t {
    std::string message;
    std::optional<std::string> file;
    std::optional<std::uint64_t> line;

    auto operator<=>(const diagnostic_t&) const = default;
};

struct report_t {
    std::optional<coverage_t> coverage;
    std::vector<diagnostic_t> diagnostics;
};

}
