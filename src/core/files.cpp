#include "core/files.h"

#include <windows.h>

#include <algorithm>

namespace obex {

bool WriteFileFlushed(const std::filesystem::path& path, std::span<const uint8_t> data) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    bool ok = true;
    while (ok && !data.empty()) {
        const DWORD chunk = static_cast<DWORD>(std::min<size_t>(data.size(), 1 << 20));
        DWORD written = 0;
        ok = WriteFile(file, data.data(), chunk, &written, nullptr) && written > 0;
        data = data.subspan(written);
    }
    if (ok && !FlushFileBuffers(file)) {
        // Some network drives can't flush; that alone doesn't mean the write failed.
        const DWORD error = GetLastError();
        ok = error == ERROR_INVALID_FUNCTION || error == ERROR_NOT_SUPPORTED;
    }
    if (!CloseHandle(file)) ok = false;
    if (!ok) DeleteFileW(path.c_str());
    return ok;
}

bool WriteFileFlushed(const std::filesystem::path& path, std::string_view text) {
    return WriteFileFlushed(path, std::span(reinterpret_cast<const uint8_t*>(text.data()), text.size()));
}

}  // namespace obex
