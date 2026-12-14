#pragma once

#include <filesystem>
#include <string_view>

namespace vr {

[[nodiscard]] std::filesystem::path executableDirectory();
[[nodiscard]] std::filesystem::path runtimeFile(std::string_view relativePath);

} // namespace vr

