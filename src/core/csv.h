#pragma once

#include "core/vault.h"

#include <string>
#include <string_view>
#include <vector>

namespace obex {

// RFC 4180: quoted fields may hold commas, quotes ("") and line breaks.
std::vector<std::vector<std::wstring>> ParseCsv(std::wstring_view text);

// What a CSV has that ImportBrowserCsv doesn't import.
struct CsvLeftovers {
    int rows = 0;  // Left out: no username, password or note. Blank rows don't count.
    // Columns with data that Obex doesn't import, such as 2FA secrets. Only a
    // short list of browser metadata is left out of here.
    std::vector<std::wstring> columns;
    bool Any() const { return rows > 0 || !columns.empty(); }
};

// The password export of Chrome and Edge: name,url,username,password,note.
// Columns are found by header, in any order; extra ones go to `leftovers`.
// Returns false if the header has no password column.
bool ImportBrowserCsv(std::wstring_view text, std::vector<Entry>& entries, CsvLeftovers* leftovers = nullptr);

struct MergeResult {
    int added = 0;
    int duplicates = 0;  // Every field, notes included, was already there
};
// Moves the imported entries that aren't in the vault yet to its end.
MergeResult MergeEntries(std::vector<Entry>& vault, std::vector<Entry>& imported, int64_t now);
std::wstring ExportBrowserCsv(const std::vector<Entry>& entries);

}  // namespace obex
