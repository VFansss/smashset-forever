// Win32-only translation unit (AGENTS.md §5.2): console attachment for the GUI-subsystem smashset.exe.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdio>
#include <iostream>

#include "platform/console/console.hpp"

namespace smashset::platform {
namespace {

[[nodiscard]] bool has_valid_handle(DWORD std_id) noexcept {
    const HANDLE h = GetStdHandle(std_id);
    return h != nullptr && h != INVALID_HANDLE_VALUE && GetFileType(h) != FILE_TYPE_UNKNOWN;
}

void rebind_std_streams() noexcept {
    FILE* stream = nullptr;
    (void)freopen_s(&stream, "CONOUT$", "w", stdout);
    (void)freopen_s(&stream, "CONOUT$", "w", stderr);
    (void)freopen_s(&stream, "CONIN$", "r", stdin);
    std::ios::sync_with_stdio(true);
    std::cout.clear();
    std::cerr.clear();
    std::cin.clear();
}

}  // namespace

void setup_console(bool force_new) noexcept {
    if (has_valid_handle(STD_OUTPUT_HANDLE)) {
        return;  // Output already redirected to a pipe/file (CI, build.py smoke): keep it.
    }
    if (AttachConsole(ATTACH_PARENT_PROCESS) != 0 || (force_new && AllocConsole() != 0)) {
        rebind_std_streams();
    }
}

}  // namespace smashset::platform
