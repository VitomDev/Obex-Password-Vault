#pragma once

#include "core/vault.h"

#include <string>
#include <string_view>
#include <vector>

namespace obex {

// RFC 4180: quoted fields may hold commas, quotes ("") and line breaks.
std::vector<std::vector<std::wstring>> ParseCsv(std::wstring_view text);

// The password export of Chrome and Edge: name,url,username,password,note.
// Columns are found by header, so the order and extra columns do not matter.
// Returns false if the header has no password column. `dropped` counts the rows
// left out for having no username, password or note; blank rows don't count.
bool ImportBrowserCsv(std::wstring_view text, std::vector<Entry>& entries, int* dropped = nullptr);

struct MergeResult {
    int added = 0;
    int duplicates = 0;  // Every field, notes included, was already there
};
// Moves the imported entries that aren't in the vault yet to its end.
MergeResult MergeEntries(std::vector<Entry>& vault, std::vector<Entry>& imported, int64_t now);
std::wstring ExportBrowserCsv(const std::vector<Entry>& entries);

}  // namespace obex
