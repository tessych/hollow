#include <hollow/coverage/lcov.hpp>
#include <hollow/coverage/llvm_json.hpp>
#include <hollow/sdk/html.hpp>
#include <hollow/sdk/json.hpp>

#include <algorithm>
#include <array>
#include <exception>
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
              "Input formats:";
    for (const auto& reader : readers)
        stream << ' ' << reader.name;

    stream << "\nUse - for standard input. The converted report is written to standard output.\n"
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

}

int main(int argc, char* argv[]) try {
    if (argc == 2 && std::string_view{argv[1]} == "--help") {
        print_usage(std::cout);
        return 0;
    }

    if (argc != 5 || std::string_view{argv[1]} != "convert") {
        print_usage(std::cerr);
        return 2;
    }

    const auto reader = std::ranges::find(readers, std::string_view{argv[2]}, &reader_t::name);
    const std::string_view target = argv[3];
    if (reader == readers.end() || (target != "json" && target != "html")) {
        print_usage(std::cerr);
        return 2;
    }

    const auto report = read_report(*reader, argv[4]);
    if (!report) {
        std::cerr << "hollow: " << report.error() << '\n';
        return 1;
    }

    const auto output = target == "html" ? hollow::export_html(*report) : hollow::export_json(*report);
    if (!output) {
        std::cerr << "hollow: " << output.error() << '\n';
        return 1;
    }

    if (!(std::cout << *output << std::flush)) {
        std::cerr << "hollow: Cannot write converted report\n";
        return 1;
    }
    return 0;
} catch (const std::exception& error) {
    std::cerr << "hollow: " << error.what() << '\n';
    return 1;
}
