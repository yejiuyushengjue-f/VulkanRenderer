#include "Core/RuntimePaths.hpp"

#include <stdexcept>
#include <string>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace vr {

std::filesystem::path executableDirectory()
{
#if defined(_WIN32)
    std::vector<wchar_t> buffer(512);
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) {
            throw std::runtime_error("Failed to query the executable path");
        }
        if (length < buffer.size()) {
            return std::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
        }
        buffer.resize(buffer.size() * 2);
    }
#elif defined(__APPLE__)
    uint32_t requiredSize = 0;
    _NSGetExecutablePath(nullptr, &requiredSize);
    std::vector<char> buffer(requiredSize);
    if (_NSGetExecutablePath(buffer.data(), &requiredSize) != 0) {
        throw std::runtime_error("Failed to query the executable path");
    }
    return std::filesystem::weakly_canonical(buffer.data()).parent_path();
#elif defined(__linux__)
    return std::filesystem::read_symlink("/proc/self/exe").parent_path();
#else
    return std::filesystem::current_path();
#endif
}

std::filesystem::path runtimeFile(std::string_view relativePath)
{
    const std::filesystem::path path = executableDirectory() / std::filesystem::path(relativePath);
    if (!std::filesystem::is_regular_file(path)) {
        throw std::runtime_error("Required runtime file does not exist: " + path.string());
    }
    return path;
}

} // namespace vr

