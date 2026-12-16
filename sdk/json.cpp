#include <hollow/sdk/json.hpp>

#include <nlohmann/json.hpp>
#include <utility>

namespace hollow {
namespace {

using nlohmann::json;

constexpr auto report_type = "hollow.report";
constexpr unsigned report_version = 1;

}

import_result read_json(std::span<const std::byte> data) {
    if (data.empty())
        return std::unexpected("Empty Hollow report");

    try {
        const auto* begin = reinterpret_cast<const char*>(data.data());
        const auto root = json::parse(begin, begin + data.size());
        if (root.at("type") != report_type)
            return std::unexpected("Expected a Hollow report");

        const auto& version = root.at("version");
        if (!version.is_number_unsigned() || version != report_version)
            return std::unexpected("Unsupported Hollow report version");

        report_t report;
        if (root.contains("coverage")) {
            const auto& coverage = root.at("coverage");
            const auto& covered = coverage.at("covered_lines");
            const auto& total = coverage.at("total_lines");
            if (!covered.is_number_unsigned() || !total.is_number_unsigned())
                return std::unexpected("Expected unsigned line counts");
            if (covered > total)
                return std::unexpected("Covered line count exceeds total line count");

            report.coverage = coverage_t{covered.get<std::uint64_t>(), total.get<std::uint64_t>()};
        }

        const auto& diagnostics = root.at("diagnostics");
        if (!diagnostics.is_array())
            return std::unexpected("Expected a diagnostics array");

        report.diagnostics.reserve(diagnostics.size());
        for (const auto& item : diagnostics) {
            auto& diagnostic = report.diagnostics.emplace_back();
            diagnostic.message = item.at("message").get<std::string>();
            if (item.contains("file"))
                diagnostic.file = item.at("file").get<std::string>();
            if (!item.contains("line"))
                continue;

            const auto& line = item.at("line");
            if (!line.is_number_unsigned())
                return std::unexpected("Expected an unsigned diagnostic line number");

            diagnostic.line = line.get<std::uint64_t>();
        }

        return report;
    } catch (const json::exception& error) {
        return std::unexpected(std::string{"Invalid Hollow report: "} + error.what());
    }
}

std::expected<std::string, std::string> export_json(const report_t& report) {
    json root = {{"type", report_type}, {"version", report_version}, {"diagnostics", json::array()}};
    if (report.coverage) {
        const auto [covered, total] = *report.coverage;
        if (covered > total)
            return std::unexpected("Covered line count exceeds total line count");

        root["coverage"] = {{"covered_lines", covered}, {"total_lines", total}};
    }

    auto& diagnostics = root.at("diagnostics");
    for (const auto& diagnostic : report.diagnostics) {
        json item = {{"message", diagnostic.message}};
        if (diagnostic.file)
            item["file"] = *diagnostic.file;
        if (diagnostic.line)
            item["line"] = *diagnostic.line;
        diagnostics.push_back(std::move(item));
    }

    try {
        return root.dump(2);
    } catch (const json::exception& error) {
        return std::unexpected(std::string{"Cannot serialize Hollow report: "} + error.what());
    }
}

}
