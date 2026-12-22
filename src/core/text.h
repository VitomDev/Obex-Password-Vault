#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace obex {

std::string ToUtf8(std::wstring_view text);
std::wstring FromUtf8(std::string_view text);
// The text of a file, or nothing if a single character of it can't be read for
// sure: UTF-8, or UTF-16 with a byte order mark. No replacement characters and
// no NULs. The mark itself is left out.
std::optional<std::wstring> DecodeStrict(std::string_view bytes);

// "\n", "\r" or "\r\n" to "\r\n", the line break edit controls and the
// clipboard expect.
std::wstring ToWindowsLineBreaks(std::wstring_view text);
// Any line break to "\n", the form QR payloads use.
std::wstring ToUnixLineBreaks(std::wstring_view text);

bool HasVisibleText(std::wstring_view text);
std::wstring Trim(std::wstring_view text);

bool StartsWithNoCase(std::wstring_view text, std::wstring_view prefix);
bool ContainsNoCase(std::wstring_view text, std::wstring_view part);

// Short single-line preview for menus and lists, ending in an ellipsis when cut.
std::wstring OneLinePreview(std::wstring_view text, size_t maxLength);

}  // namespace obex
