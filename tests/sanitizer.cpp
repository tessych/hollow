#include <hollow/sdk/sanitizer.hpp>

#include <iostream>

namespace {

hollow::import_result parse(std::string_view text) {
    return hollow::read_sanitizer(std::as_bytes(std::span{text}));
}

}

int main() {
    constexpr std::string_view log =
        "==17==ERROR: AddressSanitizer: heap-buffer-overflow\r\n"
        "SUMMARY: AddressSanitizer: heap-buffer-overflow\r\n"
        "C:\\src dir\\test.cpp:42:8: runtime error: signed integer overflow\n"
        "src/main.cpp:7: runtime error: division by zero\n"
        "WARNING: MemorySanitizer: use-of-uninitialized-value";

    const auto report = parse(log);
    if (!report || report->coverage || report->diagnostics.size() != 4) {
        std::cerr << "Expected four diagnostics without coverage\n";
        return 1;
    }

    const auto& entries = report->diagnostics;
    if (entries[0].message != "ERROR: AddressSanitizer: heap-buffer-overflow" ||
        entries[0].file || entries[0].line ||
        entries[1].file != "C:\\src dir\\test.cpp" || entries[1].line != 42 ||
        entries[1].message != "runtime error: signed integer overflow" ||
        entries[2].file != "src/main.cpp" || entries[2].line != 7 ||
        entries[3].message != "WARNING: MemorySanitizer: use-of-uninitialized-value") {
        std::cerr << "Unexpected diagnostic content\n";
        return 1;
    }

    if (parse("") || parse("SUMMARY: AddressSanitizer: error") ||
        parse("src/main.cpp:0: runtime error: invalid line") ||
        parse("WARNING: MemorySanitizer: ") ||
        parse(std::string_view{"\0", 1})) {
        std::cerr << "Accepted invalid input\n";
        return 1;
    }
}
