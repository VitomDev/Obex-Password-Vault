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

bool IsPlainRelativeName(std::wstring_view name) {
    // A colon means a drive ("C:x") or an alternate stream ("x:y").
    if (name.empty() || name.find(L':') != std::wstring_view::npos) return false;
    for (size_t start = 0; start <= name.size();) {
        const size_t end = std::min(name.find_first_of(L"\\/", start), name.size());
        const std::wstring_view part = name.substr(start, end - start);
        start = end + 1;
        // Windows ignores dots and spaces at the end, so ".. " is ".." too. An
        // empty first part is a root ("\x") or a network path ("\\server").
        if (part != L"." && part.find_last_not_of(L". ") == std::wstring_view::npos) return false;
    }
    return true;
}

}  // namespace obex
