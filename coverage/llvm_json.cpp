#include <hollow/coverage/llvm_json.hpp>

#include <nlohmann/json.hpp>

namespace hollow {

import_result read_llvm_json(std::span<const std::byte> data) {
    if (data.empty())
        return std::unexpected("Empty LLVM coverage report");

    const auto* begin = reinterpret_cast<const char*>(data.data());
    const auto root = nlohmann::json::parse(begin, begin + data.size(), nullptr, false);
    if (root.is_discarded())
        return std::unexpected("Invalid JSON");

    try {
        if (root.at("type") != "llvm.coverage.json.export")
            return std::unexpected("Expected an llvm-cov export");

        const auto& version = root.at("version");
        if (version != "2.0.1" && version != "3.0.1" && version != "3.1.0")
            return std::unexpected("Unsupported LLVM coverage version");

        const auto& reports = root.at("data");
        if (!reports.is_array() || reports.size() != 1)
            return std::unexpected("Expected one LLVM coverage data entry");

        const auto& lines = reports.front().at("totals").at("lines");
        const auto& covered = lines.at("covered");
        const auto& count = lines.at("count");
        if (!covered.is_number_unsigned() || !count.is_number_unsigned())
            return std::unexpected("Expected unsigned line counts");

        const coverage_t coverage{covered.get<std::uint64_t>(), count.get<std::uint64_t>()};
        if (coverage.covered_lines > coverage.total_lines)
            return std::unexpected("Covered line count exceeds total line count");

        return report_t{coverage, {}};
    } catch (const nlohmann::json::exception& error) {
        return std::unexpected(std::string{"Invalid LLVM coverage report: "} + error.what());
    }
}

}
