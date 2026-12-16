#include <hollow/sdk/import.hpp>

#include <utility>

namespace hollow {

std::expected<void, std::string> c_report_importer::register_reader(
    std::string format, report_reader reader) {
    if (format.empty() || !reader)
        return std::unexpected("A format name and reader are required");

    if (!readers_.try_emplace(std::move(format), std::move(reader)).second)
        return std::unexpected("Report format already registered");

    return {};
}

import_result c_report_importer::read(
    std::string_view format, std::span<const std::byte> data) const {
    const auto it = readers_.find(format);
    if (it == readers_.end())
        return std::unexpected("Unknown report format");

    auto result = it->second(data);
    if (!result)
        return result;

    const auto& coverage = result->coverage;
    if (coverage && coverage->covered_lines > coverage->total_lines)
        return std::unexpected("Covered line count exceeds total line count");

    return result;
}

}
