#include <hollow/coverage/lcov.hpp>
#include <hollow/coverage/llvm_json.hpp>
#include <hollow/sdk/compare.hpp>
#include <hollow/sdk/html.hpp>
#include <hollow/sdk/json.hpp>

#include <algorithm>
#include <array>
#include <exception>
#include <format>
#include <fstream>
#include <iostream>
#include <span>
#include <string>
#include <string_view>

namespace {

struct reader_t {
    std::string_view name;
    decltype(&hollow::read_json) read;
};

constexpr std::array readers{
    reader_t{"lcov", hollow::read_lcov},
    reader_t{"llvm-json", hollow::read_llvm_json},
    reader_t{"json", hollow::read_json}
};

void print_usage(std::ostream& stream) {
    stream << "Usage: hollow convert <input-format> <json|html> <file|->\n"
              "       hollow compare <input-format> <baseline> <current>\n"
              "Input formats:";
    for (const auto& reader : readers)
        stream << ' ' << reader.name;

    stream << "\nUse - for one input. Results are written to standard output.\n"
              "Example: hollow convert lcov html coverage.info > report.html\n";
}

hollow::import_result read_report(const reader_t& reader, const char* path) {
    std::ifstream file;
    const bool use_stdin = std::string_view{path} == "-";
    if (!use_stdin) {
        file.open(path, std::ios::binary);
        if (!file)
            return std::unexpected(std::string{"Cannot open "} + path);
    }

    std::istream& input = use_stdin ? std::cin : file;
    std::string data;
    std::array<char, 16384> buffer;
    while (input.read(buffer.data(), buffer.size()))
        data.append(buffer.data(), buffer.size());

    if (input.bad() || !input.eof())
        return std::unexpected(std::string{"Cannot read "} + path);

    data.append(buffer.data(), input.gcount());
    return reader.read(std::as_bytes(std::span{data}));
}

std::expected<std::string, std::string> compare_reports(
    const reader_t& reader, const char* baseline_path, const char* current_path) {
    const auto baseline = read_report(reader, baseline_path);
    if (!baseline)
        return std::unexpected("Baseline: " + baseline.error());

    const auto current = read_report(reader, current_path);
    if (!current)
        return std::unexpected("Current: " + current.error());

    const auto change = hollow::compare_coverage(*baseline, *current);
    if (!change)
        return std::unexpected(change.error());

    const auto& before = *baseline->coverage;
    const auto& after = *current->coverage;
    const auto points = change->percentage_points
        ? std::format("{:+.2f} pp", *change->percentage_points)
        : "unavailable";
    return std::format("Covered lines: {}/{} -> {}/{} ({}{})\nCoverage change: {}\n",
                       before.covered_lines, before.total_lines, after.covered_lines,
                       after.total_lines, change->decreased ? "-" : "+",
                       change->line_difference, points);
}

std::expected<std::string, std::string> convert_report(
    const reader_t& reader, std::string_view target, const char* path) {
    const auto report = read_report(reader, path);
    if (!report)
        return std::unexpected(report.error());

    return target == "html" ? hollow::export_html(*report) : hollow::export_json(*report);
}

}

int main(int argc, char* argv[]) try {
    if (argc == 2 && std::string_view{argv[1]} == "--help") {
        print_usage(std::cout);
        return 0;
    }

    if (argc != 5) {
        print_usage(std::cerr);
        return 2;
    }

    const std::string_view command = argv[1];
    const auto reader = std::ranges::find(readers, std::string_view{argv[2]}, &reader_t::name);
    const std::string_view first = argv[3];
    const bool convert = command == "convert" && (first == "json" || first == "html");
    const bool compare = command == "compare" && !(first == "-" && std::string_view{argv[4]} == "-");
    if (reader == readers.end() || (!convert && !compare)) {
        print_usage(std::cerr);
        return 2;
    }

    const auto output = compare ? compare_reports(*reader, argv[3], argv[4])
                                : convert_report(*reader, first, argv[4]);
    if (!output) {
        std::cerr << "hollow: " << output.error() << '\n';
        return 1;
    }

    if (!(std::cout << *output << std::flush)) {
        std::cerr << "hollow: Cannot write output\n";
        return 1;
    }
    return 0;
} catch (const std::exception& error) {
    std::cerr << "hollow: " << error.what() << '\n';
    return 1;
}
