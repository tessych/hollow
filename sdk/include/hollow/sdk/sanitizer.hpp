#pragma once

#include <hollow/sdk/import.hpp>

namespace hollow {

[[nodiscard]] import_result read_sanitizer(std::span<const std::byte> data);

}
