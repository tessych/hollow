#include <hollow/sdk/report_store.hpp>

#include <iostream>

int main() {
    auto db = hollow::c_report_store::open(":memory:");
    if (!db) {
        std::cerr << db.error() << '\n';
        return 1;
    }

    hollow::report_t original;
    original.coverage = hollow::coverage_t{4, 9};
    if (!db->save("baseline", original) || db->project_info()) {
        std::cerr << "Expected a report store without project metadata\n";
        return 1;
    }

    if (db->initialize_project("") || db->initialize_project(" \t") ||
        db->initialize_project("invalid\nname") ||
        db->initialize_project(std::string_view{"a\0b", 3})) {
        std::cerr << "Accepted an invalid project name\n";
        return 1;
    }

    constexpr std::string_view name = "Parser's regression suite";
    if (!db->initialize_project(name) || db->initialize_project("replacement")) {
        std::cerr << "Project initialization must succeed exactly once\n";
        return 1;
    }

    const auto info = db->project_info();
    if (!info || info->name != name || info->created_utc.empty() || info->report_count != 1) {
        std::cerr << "Incorrect project metadata\n";
        return 1;
    }

    const auto baseline = db->load("baseline");
    if (!baseline || !baseline->coverage || baseline->coverage->covered_lines != 4 ||
        baseline->coverage->total_lines != 9) {
        std::cerr << "Existing report changed during initialization\n";
        return 1;
    }

    if (!db->save("current", original) || db->save("current", original)) {
        std::cerr << "Unexpected result saving a duplicate report\n";
        return 1;
    }

    const auto updated = db->project_info();
    if (!updated || updated->report_count != 2 || updated->created_utc != info->created_utc) {
        std::cerr << "Incorrect metadata after saving a report\n";
        return 1;
    }
}
