#include <hollow/coverage/lcov.hpp>
#include <hollow/coverage/llvm_json.hpp>
#include <hollow/sdk/compare.hpp>
#include <hollow/sdk/html.hpp>
#include <hollow/sdk/json.hpp>
#include <hollow/sdk/report_store.hpp>
#include <hollow/sdk/sanitizer.hpp>
#include <hollow/sdk/sarif.hpp>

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
    reader_t{"json", hollow::read_json},
    reader_t{"sarif", hollow::read_sarif},
    reader_t{"sanitizer", hollow::read_sanitizer}
};

void print_usage(std::ostream& stream) {
    stream << "Usage: hollow convert <input-format> <json|html|sarif> <file|->\n"
              "       hollow compare <coverage-format> <baseline> <current>\n"
              "       hollow compare --db <database> <baseline-name> <current-name>\n"
              "       hollow diagnostics <input-format> [baseline] <current>\n"
              "       hollow diagnostics --db <database> [baseline-name] <current-name>\n"
              "       hollow project init <database> <name>\n"
              "       hollow project info <database>\n"
              "       hollow save <input-format> <database> <name> <file|->\n"
              "       hollow list <database>\n"
              "       hollow export <database> <name> <json|html|sarif>\n"
              "Input formats:";
    for (const auto& reader : readers)
        stream << ' ' << reader.name;

    stream << "\ncompare requires line coverage. diagnostics groups by message, file and line.\n"
              "sanitizer reads plain-text ASan, UBSan and MSan diagnostic headers.\n"
              "Use - for one input. Results are written to standard output.\n"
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

using command_result = std::expected<std::string, std::string>;
using store = hollow::c_report_store;

std::string render_diagnostics(const hollow::report_t& baseline, const hollow::report_t& current,
                               bool comparing) {
    const auto groups = hollow::compare_diagnostics(baseline, current);
    auto output = std::format("Diagnostic groups: {}\n", groups.size());
    for (const auto& [diagnostic, counts] : groups) {
        if (comparing) {
            std::string_view status = "unchanged";
            if (!counts.baseline)
                status = "new";
            else if (!counts.current)
                status = "absent";
            else if (counts.baseline != counts.current)
                status = "changed";
            output += std::format("[{} {} -> {}] ", status, counts.baseline, counts.current);
        } else {
            output += std::format("[{}] ", counts.current);
        }

        if (diagnostic.file)
            output += std::format("{:?}", *diagnostic.file);
        if (diagnostic.line)
            output += std::format(":{}", *diagnostic.line);
        if (diagnostic.file || diagnostic.line)
            output += " ";
        output += std::format("{:?}\n", diagnostic.message);
    }
    return output;
}

command_result compare_reports(const auto& load, std::span<char*> inputs, bool diagnostics) {
    if (inputs.size() == 1) {
        const auto report = load(inputs.front());
        if (!report)
            return std::unexpected(report.error());
        return render_diagnostics({}, *report, false);
    }

    const auto baseline = load(inputs.front());
    if (!baseline)
        return std::unexpected("Baseline: " + baseline.error());

    const auto current = load(inputs.back());
    if (!current)
        return std::unexpected("Current: " + current.error());

    if (diagnostics)
        return render_diagnostics(*baseline, *current, true);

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

command_result compare_stored(const char* path, std::span<char*> inputs, bool diagnostics) {
    const auto db = store::open(path, store::access_mode::read_only);
    if (!db)
        return std::unexpected(db.error());

    return compare_reports([&db](const char* name) { return db->load(name); }, inputs, diagnostics);
}

command_result render(const hollow::import_result& report, std::string_view target) {
    if (!report)
        return std::unexpected(report.error());

    if (target == "sarif")
        return hollow::export_sarif(*report);

    return target == "html" ? hollow::export_html(*report) : hollow::export_json(*report);
}

command_result initialize_project(const char* path, std::string_view name) {
    if (std::string_view{path} == ":memory:")
        return std::unexpected("Projects require a persistent database");
    if (auto valid = store::validate_project_name(name); !valid)
        return std::unexpected(valid.error());

    auto db = store::open(path);
    if (!db)
        return std::unexpected(db.error());
    if (auto initialized = db->initialize_project(name); !initialized)
        return std::unexpected(initialized.error());

    return std::format("Initialized project {:?}\n", name);
}

command_result project_info(const char* path) {
    const auto db = store::open(path, store::access_mode::read_only);
    if (!db)
        return std::unexpected(db.error());

    const auto info = db->project_info();
    if (!info)
        return std::unexpected(info.error());

    return std::format("Project: {:?}\nCreated (UTC): {}\nReports: {}\n",
                       info->name, info->created_utc, info->report_count);
}

command_result save_report(const reader_t& reader, const char* path,
                           std::string_view name, const char* input) {
    if (name.empty() || name.find_first_of("\r\n") != name.npos)
        return std::unexpected("Expected a nonempty, single-line report name");
    if (std::string_view{path} == ":memory:")
        return std::unexpected("Saving requires a persistent database");

    const auto report = read_report(reader, input);
    if (!report)
        return std::unexpected(report.error());

    auto db = store::open(path);
    if (!db)
        return std::unexpected(db.error());
    if (auto saved = db->save(name, *report); !saved)
        return std::unexpected(saved.error());

    return std::string{};
}

command_result list_reports(const char* path) {
    const auto db = store::open(path, store::access_mode::read_only);
    if (!db)
        return std::unexpected(db.error());

    const auto names = db->names();
    if (!names)
        return std::unexpected(names.error());

    std::string output;
    for (const auto& name : *names) {
        output += name;
        output += '\n';
    }
    return output;
}

command_result export_report(const char* path, std::string_view name, std::string_view target) {
    const auto db = store::open(path, store::access_mode::read_only);
    if (!db)
        return std::unexpected(db.error());

    return render(db->load(name), target);
}

bool is_output_format(std::string_view format) {
    return format == "json" || format == "html" || format == "sarif";
}

int write_result(const command_result& output) {
    if (!output) {
        std::cerr << "hollow: " << output.error() << '\n';
        return 1;
    }

    if (!(std::cout << *output << std::flush)) {
        std::cerr << "hollow: Cannot write output\n";
        return 1;
    }
    return 0;
}

}

int main(int argc, char* argv[]) try {
    const std::string_view command = argc > 1 ? argv[1] : "";
    if (command == "--help" && argc == 2) {
        print_usage(std::cout);
        return 0;
    }
    if (command == "project" && argc == 5 && std::string_view{argv[2]} == "init")
        return write_result(initialize_project(argv[3], argv[4]));
    if (command == "project" && argc == 4 && std::string_view{argv[2]} == "info")
        return write_result(project_info(argv[3]));
    if (command == "list" && argc == 3)
        return write_result(list_reports(argv[2]));
    if (command == "export" && argc == 5 && is_output_format(argv[4]))
        return write_result(export_report(argv[2], argv[3], argv[4]));

    const bool diagnostics = command == "diagnostics";
    const bool comparison = diagnostics || command == "compare";
    if (comparison && (argc == 6 || (diagnostics && argc == 5)) &&
        std::string_view{argv[2]} == "--db") {
        const auto inputs = std::span{argv + 4, argv + argc};
        return write_result(compare_stored(argv[3], inputs, diagnostics));
    }

    if (argc >= 4) {
        const auto reader = std::ranges::find(readers, std::string_view{argv[2]}, &reader_t::name);
        if (reader != readers.end()) {
            if (command == "save" && argc == 6)
                return write_result(save_report(*reader, argv[3], argv[4], argv[5]));
            if (command == "convert" && argc == 5 && is_output_format(argv[3]))
                return write_result(render(read_report(*reader, argv[4]), argv[3]));
            if (comparison && (argc == 5 || (diagnostics && argc == 4)) &&
                (argc == 4 || std::string_view{argv[3]} != "-" || std::string_view{argv[4]} != "-")) {
                const auto load = [reader](const char* path) { return read_report(*reader, path); };
                return write_result(compare_reports(load, std::span{argv + 3, argv + argc}, diagnostics));
            }
        }
    }

    print_usage(std::cerr);
    return 2;
} catch (const std::exception& error) {
    std::cerr << "hollow: " << error.what() << '\n';
    return 1;
}
