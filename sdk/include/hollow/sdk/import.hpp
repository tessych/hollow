#pragma once

#include <hollow/core/report.hpp>

#include <cstddef>
#include <expected>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>

namespace hollow {

using import_result = std::expected<report_t, std::string>;
using report_reader = std::function<import_result(std::span<const std::byte>)>;

class c_report_importer {
public:
    [[nodiscard]] std::expected<void, std::string> register_reader(
        std::string format, report_reader reader);

    [[nodiscard]] import_result read(
        std::string_view format, std::span<const std::byte> data) const;

private:
    std::map<std::string, report_reader, std::less<>> readers_;
};

}
