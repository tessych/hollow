#pragma once

#include <hollow/sdk/import.hpp>

namespace hollow {

[[nodiscard]] import_result read_llvm_json(std::span<const std::byte> data);

}
