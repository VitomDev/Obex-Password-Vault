#pragma once

#include "core/vault.h"

#include <string>
#include <string_view>
#include <vector>

namespace obex {

// Reads RFC 4180 strictly: quoted fields may hold commas, quotes ("") and line
// breaks, a quote opens a field only at its start, and nothing but a comma or a
// line break may follow the closing one.
struct CsvFile {
    std::vector<std::vector<std::wstring>> rows;  // Blank lines left out
    std::vector<int> lines;                       // Where each row starts, from 1
    int malformedLine = 0;                        // Not a CSV from here on; no rows then
    // The first line that a careless program may have meant otherwise: a quote
    // inside an unquoted field (kept as text), a blank line or another kind of
    // line break, which can be the end of an unquoted value.
    int oddLine = 0;
};
CsvFile ParseCsv(std::wstring_view text);

// Why a CSV isn't in the entries exactly as written, value by value.
struct CsvReport {
    int malformedLine = 0;  // Nothing was imported
    int doubtfulLine = 0;   // CsvFile::oddLine, or a row with more or fewer values than the header
    int emptyRows = 0;      // Left out: no username, password or note. Blank lines don't count.
    // Columns with data that Obex doesn't import, such as 2FA secrets: a well
    // known name in quotes, or "column 3". Never text from the file, which may
    // be a password if it has no header. Only a short list of browser metadata
    // is left out of here.
    std::vector<std::wstring> columns;
    bool Exact() const { return !malformedLine && !doubtfulLine && !emptyRows && columns.empty(); }
};

// The password export of Chrome and Edge: name,url,username,password,note.
// Columns are found by header, in any order. Returns false if the file is
// malformed or its header doesn't have a password and another known column.
bool ImportBrowserCsv(std::wstring_view text, std::vector<Entry>& entries, CsvReport* report = nullptr);

struct MergeResult {
    int added = 0;
    int duplicates = 0;  // Every field, notes included, was already there
};
// Copies the imported entries that aren't in the vault yet to its end.
MergeResult MergeEntries(std::vector<Entry>& vault, const std::vector<Entry>& imported, int64_t now);
// True if every imported entry is in `saved` with exactly the same fields.
bool ContainsAll(const std::vector<Entry>& saved, const std::vector<Entry>& imported);
std::wstring ExportBrowserCsv(const std::vector<Entry>& entries);

}  // namespace obex
