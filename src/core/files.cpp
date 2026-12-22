#include "core/files.h"

#include "core/crypto.h"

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

bool HeldFile::Open(const std::filesystem::path& path) {
    Close();
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ | DELETE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    held_ = file != INVALID_HANDLE_VALUE;
    if (!held_) {
        file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    }
    if (file == INVALID_HANDLE_VALUE) return false;
    file_ = file;
    return true;
}

void HeldFile::Close() {
    if (file_) CloseHandle(file_);
    file_ = nullptr;
    held_ = false;
    hash_.clear();
}

bool HeldFile::HasOtherNames() const {
    BY_HANDLE_FILE_INFORMATION info{};
    return file_ && GetFileInformationByHandle(file_, &info) && info.nNumberOfLinks > 1;
}

std::optional<std::string> HeldFile::Read(size_t limit) {
    hash_.clear();
    LARGE_INTEGER size{};
    LARGE_INTEGER start{};
    if (!file_ || !GetFileSizeEx(file_, &size) || static_cast<ULONGLONG>(size.QuadPart) > limit) return std::nullopt;
    if (!SetFilePointerEx(file_, start, nullptr, FILE_BEGIN)) return std::nullopt;
    // One more byte than its size: that read has to find the end.
    std::string bytes(static_cast<size_t>(size.QuadPart) + 1, '\0');
    size_t at = 0;
    DWORD read = 0;
    bool ok = true;
    do {
        const DWORD chunk = static_cast<DWORD>(std::min<size_t>(bytes.size() - at, 1 << 20));
        ok = ReadFile(file_, bytes.data() + at, chunk, &read, nullptr) != FALSE;
        at += read;
    } while (ok && read > 0 && at < bytes.size());
    if (!ok || at != static_cast<size_t>(size.QuadPart)) {
        Wipe(bytes);
        return std::nullopt;
    }
    bytes.resize(at);
    hash_ = Hash(HashAlgorithm::Sha256, std::span(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()));
    return bytes;
}

HeldFile::Deleted HeldFile::Delete() {
    if (!held_ || hash_.empty()) return Deleted::Failed;
    // Nobody can have written to it, except on a drive that ignores the lock.
    const std::vector<uint8_t> before = hash_;
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file_, &size)) return Deleted::Failed;
    auto now = Read(static_cast<size_t>(size.QuadPart));
    if (now) Wipe(*now);
    if (!now || hash_ != before) return Deleted::Changed;
    // Last, because holding the file doesn't prevent new links.
    if (HasOtherNames()) return Deleted::OtherNames;
    FILE_DISPOSITION_INFO disposition{TRUE};
    if (!SetFileInformationByHandle(file_, FileDispositionInfo, &disposition, sizeof(disposition))) return Deleted::Failed;
    Close();
    return Deleted::Yes;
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
