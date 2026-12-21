#include <hollow/sdk/sanitizer.hpp>

#include <charconv>
#include <utility>

namespace hollow {
namespace {

std::optional<std::uint64_t> parse_position(std::string_view value) {
    std::uint64_t position{};
    const auto end = value.data() + value.size();
    const auto [ptr, error] = std::from_chars(value.data(), end, position);
    if (error != std::errc{} || ptr != end || position == 0)
        return std::nullopt;

    return position;
}

void set_location(diagnostic_t& diagnostic, std::string_view location) {
    const auto last = location.rfind(':');
    if (last == location.npos)
        return;

    auto line = parse_position(location.substr(last + 1));
    if (!line)
        return;

    auto file = location.substr(0, last);
    const auto previous = file.rfind(':');
    if (previous != file.npos) {
        if (const auto number = parse_position(file.substr(previous + 1))) {
            line = number;
            file = file.substr(0, previous);
        }
    }

    if (!file.empty()) {
        diagnostic.file = file;
        diagnostic.line = line;
    }
}

std::string_view strip_prefix(std::string_view row) {
    const auto first = row.find_first_not_of(" \t");
    if (first == row.npos)
        return {};

    row.remove_prefix(first);
    if (!row.starts_with("=="))
        return row;

    const auto end = row.find("==", 2);
    if (end == row.npos || !parse_position(row.substr(2, end - 2)))
        return row;

    const auto start = row.find_first_not_of(" \t", end + 2);
    return start == row.npos ? std::string_view{} : row.substr(start);
}

std::optional<diagnostic_t> parse_header(std::string_view row) {
    row = strip_prefix(row);
    constexpr std::string_view runtime_error = ": runtime error: ";
    const auto marker = row.find(runtime_error);
    diagnostic_t diagnostic;
    if (marker != row.npos && marker + runtime_error.size() < row.size()) {
        set_location(diagnostic, row.substr(0, marker));
        if (!diagnostic.line)
            return std::nullopt;

        diagnostic.message = row.substr(marker + 2);
        return diagnostic;
    }

    for (std::string_view prefix : {"ERROR: AddressSanitizer", "WARNING: MemorySanitizer",
                                    "ERROR: UndefinedBehaviorSanitizer"}) {
        if (!row.starts_with(prefix))
            continue;

        const auto detail = row.substr(prefix.size());
        if (!detail.starts_with(':') && !detail.starts_with(' '))
            continue;
        if (detail.find_first_not_of(": \t") == detail.npos)
            continue;

        diagnostic.message = row;
        return diagnostic;
    }

    return std::nullopt;
}

}

import_result read_sanitizer(std::span<const std::byte> data) {
    if (data.empty())
        return std::unexpected("Empty sanitizer report");

    std::string_view input{reinterpret_cast<const char*>(data.data()), data.size()};
    if (input.contains('\0'))
        return std::unexpected("Expected a plain-text sanitizer report");

    report_t report;
    while (!input.empty()) {
        const auto newline = input.find('\n');
        auto row = input.substr(0, newline);
        input.remove_prefix(row.size() + (newline != input.npos));
        if (row.ends_with('\r'))
            row.remove_suffix(1);

        if (auto diagnostic = parse_header(row))
            report.diagnostics.push_back(std::move(*diagnostic));
    }

    if (report.diagnostics.empty())
        return std::unexpected("No supported sanitizer diagnostics found");

    return report;
}

}
