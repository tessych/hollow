#include <hollow/coverage/lcov.hpp>

#include <charconv>
#include <unordered_map>

namespace hollow {
namespace {

std::optional<std::uint64_t> parse_number(std::string_view text) {
    if (text.empty())
        return std::nullopt;

    std::uint64_t value{};
    const auto end = text.data() + text.size();
    const auto [ptr, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || ptr != end)
        return std::nullopt;

    return value;
}

}

import_result read_lcov(std::span<const std::byte> data) {
    if (data.empty())
        return std::unexpected("Empty LCOV report");

    std::string_view input{reinterpret_cast<const char*>(data.data()), data.size()};
    using line_hits = std::unordered_map<std::uint64_t, bool>;
    std::unordered_map<std::string_view, line_hits> files;
    line_hits* lines = nullptr;
    std::size_t position = 0;
    bool has_entries = false;

    while (!input.empty()) {
        ++position;
        const auto newline = input.find('\n');
        auto row = input.substr(0, newline);
        input.remove_prefix(row.size() + (newline != input.npos));
        if (row.ends_with('\r'))
            row.remove_suffix(1);
        if (row.empty() || row.starts_with('#'))
            continue;

        const auto fail = [position](std::string reason) -> import_result {
            return std::unexpected("LCOV line " + std::to_string(position) + ": " + reason);
        };

        const auto separator = row.find(':');
        const auto tag = row.substr(0, separator);
        const auto value = separator == row.npos ? std::string_view{} : row.substr(separator + 1);
        if (tag == "SF" || tag == "KF") {
            if (lines || value.empty())
                return fail("invalid source record");
            lines = &files[value];
            has_entries = false;
            continue;
        }

        if (!lines && row.starts_with("TN:"))
            continue;
        if (!lines || tag == "TN")
            return fail("misplaced record");
        if (row == "end_of_record") {
            if (!has_entries)
                return fail("section lacks DA records");
            lines = nullptr;
            continue;
        }

        if (tag != "DA")
            continue;

        const auto comma = value.find(',');
        if (comma == value.npos)
            return fail("missing execution count");

        const auto number = parse_number(value.substr(0, comma));
        const auto counts = value.substr(comma + 1);
        const auto count = parse_number(counts.substr(0, counts.find(',')));
        if (!number || *number == 0 || !count)
            return fail("invalid line number or execution count");

        auto& hit = (*lines)[*number];
        hit = hit || *count != 0;
        has_entries = true;
    }

    if (lines)
        return std::unexpected("Unterminated LCOV section");
    if (files.empty())
        return std::unexpected("No LCOV source records");

    coverage_t coverage{};
    for (const auto& file : files) {
        coverage.total_lines += file.second.size();
        for (const auto& line : file.second)
            coverage.covered_lines += line.second;
    }

    return report_t{coverage, {}};
}

}
