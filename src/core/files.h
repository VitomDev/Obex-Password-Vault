#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>

namespace obex {

// Creates or replaces a file and only returns true once every byte is on the
// disk, not just in a buffer. A half-written file is removed.
bool WriteFileFlushed(const std::filesystem::path& path, std::span<const uint8_t> data);
bool WriteFileFlushed(const std::filesystem::path& path, std::string_view text);

}  // namespace obex
