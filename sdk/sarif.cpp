#include <hollow/sdk/sarif.hpp>

#include <nlohmann/json.hpp>
#include <utility>

namespace hollow {
namespace {

using nlohmann::json;

std::expected<diagnostic_t, std::string> read_result(const json& result) {
    const auto& message = result.at("message");
    if (!message.contains("text"))
        return std::unexpected("Expected inline message.text");
    if (message.contains("arguments") && !message.at("arguments").empty())
        return std::unexpected("Message substitution is unsupported");

    diagnostic_t diagnostic;
    diagnostic.message = message.at("text").get<std::string>();
    if (!result.contains("locations"))
        return diagnostic;

    const auto& locations = result.at("locations");
    if (!locations.is_array())
        return std::unexpected("Expected a locations array");
    if (locations.empty())
        return diagnostic;

    const auto& location = locations.front();
    if (!location.is_object())
        return std::unexpected("Invalid primary location");
    if (!location.contains("physicalLocation"))
        return diagnostic;

    const auto& physical = location.at("physicalLocation");
    if (!physical.is_object())
        return std::unexpected("Invalid physical location");
    if (physical.contains("artifactLocation")) {
        const auto& artifact = physical.at("artifactLocation");
        if (!artifact.contains("uri"))
            return std::unexpected("Expected an inline artifact URI");
        diagnostic.file = artifact.at("uri").get<std::string>();
    }

    if (!physical.contains("region"))
        return diagnostic;

    const auto& region = physical.at("region");
    if (!region.is_object())
        return std::unexpected("Invalid location region");
    if (region.contains("startLine")) {
        const auto& line = region.at("startLine");
        if (!line.is_number_unsigned() || line == 0)
            return std::unexpected("Expected a positive startLine");
        diagnostic.line = line.get<std::uint64_t>();
    }

    return diagnostic;
}

}

import_result read_sarif(std::span<const std::byte> data) {
    if (data.empty())
        return std::unexpected("Empty SARIF report");

    try {
        const auto* begin = reinterpret_cast<const char*>(data.data());
        const auto root = json::parse(begin, begin + data.size());
        if (root.at("version") != "2.1.0")
            return std::unexpected("Expected SARIF 2.1.0");

        const auto& runs = root.at("runs");
        if (!runs.is_array())
            return std::unexpected("Expected a SARIF runs array");

        report_t report;
        for (const auto& run : runs) {
            if (!run.at("tool").at("driver").at("name").is_string())
                return std::unexpected("Invalid SARIF tool name");
            if (run.contains("externalPropertyFileReferences") &&
                run.at("externalPropertyFileReferences").contains("results"))
                return std::unexpected("External SARIF results are unsupported");
            if (run.contains("properties") && run.at("properties").contains("hollowCoverage")) {
                if (runs.size() != 1)
                    return std::unexpected("Hollow coverage requires a single SARIF run");

                const auto& coverage = run.at("properties").at("hollowCoverage");
                const auto& covered = coverage.at("coveredLines");
                const auto& total = coverage.at("totalLines");
                if (!covered.is_number_unsigned() || !total.is_number_unsigned() || covered > total)
                    return std::unexpected("Invalid SARIF hollowCoverage counts");

                report.coverage = coverage_t{covered.get<std::uint64_t>(), total.get<std::uint64_t>()};
            }
            if (!run.contains("results"))
                continue;

            const auto& results = run.at("results");
            if (!results.is_array())
                return std::unexpected("Expected a SARIF results array");

            for (const auto& result : results) {
                auto diagnostic = read_result(result);
                if (!diagnostic)
                    return std::unexpected("SARIF result " +
                        std::to_string(report.diagnostics.size() + 1) + ": " + diagnostic.error());

                report.diagnostics.push_back(std::move(*diagnostic));
            }
        }

        return report;
    } catch (const json::exception& error) {
        return std::unexpected(std::string{"Invalid SARIF report: "} + error.what());
    }
}

std::expected<std::string, std::string> export_sarif(const report_t& report) {
    json run;
    run["tool"]["driver"]["name"] = "Hollow";
    if (report.coverage) {
        const auto [covered, total] = *report.coverage;
        if (covered > total)
            return std::unexpected("Covered line count exceeds total line count");

        run["properties"]["hollowCoverage"] = {{"coveredLines", covered}, {"totalLines", total}};
    }

    auto& results = run["results"];
    results = json::array();
    for (const auto& diagnostic : report.diagnostics) {
        if (diagnostic.line && (!diagnostic.file || *diagnostic.line == 0))
            return std::unexpected("SARIF line numbers require a file and must be positive");

        json result;
        result["message"]["text"] = diagnostic.message;
        if (diagnostic.file) {
            if (diagnostic.file->empty())
                return std::unexpected("Empty SARIF artifact URI");

            auto& physical = result["locations"][0]["physicalLocation"];
            physical["artifactLocation"]["uri"] = *diagnostic.file;
            if (diagnostic.line)
                physical["region"]["startLine"] = *diagnostic.line;
        }
        results.push_back(std::move(result));
    }

    json root;
    root["version"] = "2.1.0";
    root["runs"].push_back(std::move(run));
    try {
        return root.dump(2);
    } catch (const json::exception& error) {
        return std::unexpected(std::string{"Cannot serialize SARIF: "} + error.what());
    }
}

}
