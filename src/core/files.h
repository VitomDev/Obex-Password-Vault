#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace obex {

// Creates or replaces a file and only returns true once every byte is on the
// disk, not just in a buffer. A half-written file is removed.
bool WriteFileFlushed(const std::filesystem::path& path, std::span<const uint8_t> data);
bool WriteFileFlushed(const std::filesystem::path& path, std::string_view text);

// A file to read and maybe delete, held so that nobody can write, rename or
// replace it in between.
class HeldFile {
public:
    HeldFile() = default;
    ~HeldFile() { Close(); }
    HeldFile(const HeldFile&) = delete;
    HeldFile& operator=(const HeldFile&) = delete;

    // If another app is using it, it's still opened, but not held.
    bool Open(const std::filesystem::path& path);
    void Close();
    bool IsHeld() const { return held_; }
    // True if the same file has another name (a hard link), which would keep the
    // data after deleting this one.
    bool HasOtherNames() const;
    // All of it, or nothing if it's bigger than `limit` or changes meanwhile.
    std::optional<std::string> Read(size_t limit);
    // Deletes it, only if it's held, still what Read() returned and has no other name.
    enum class Deleted { Yes, Changed, OtherNames, Failed };
    Deleted Delete();

private:
    void* file_ = nullptr;
    bool held_ = false;
    std::vector<uint8_t> hash_;  // SHA-256 of what was read; empty before
};

// True for a name inside the folder it is relative to: "setup.exe" or
// "sub/setup.exe", but no "..", root, drive, network path or stream.
bool IsPlainRelativeName(std::wstring_view name);

}  // namespace obex
