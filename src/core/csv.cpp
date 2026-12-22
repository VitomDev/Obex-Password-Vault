#include "core/csv.h"

#include "core/crypto.h"
#include "core/text.h"

#include <algorithm>
#include <array>
#include <cwctype>
#include <set>

namespace obex {

namespace {

std::wstring Lower(std::wstring text) {
    for (wchar_t& c : text) c = static_cast<wchar_t>(towlower(c));
    return text;
}

std::wstring Quote(const std::wstring& field) {
    if (field.find_first_of(L",\"\r\n") == std::wstring::npos) return field;
    std::wstring quoted = L"\"";
    for (wchar_t c : field) {
        if (c == L'"') quoted += L'"';
        quoted += c;
    }
    return quoted + L"\"";
}

// What Firefox adds on its own to every row. Anything else may be something the
// user typed or needs, so it isn't listed here.
bool IsBrowserMetadata(const std::wstring& column) {
    static constexpr const wchar_t* kColumns[] = {L"guid", L"formactionorigin", L"timecreated", L"timelastused", L"timepasswordchanged"};
    return std::find(std::begin(kColumns), std::end(kColumns), column) != std::end(kColumns);
}

}  // namespace

std::vector<std::vector<std::wstring>> ParseCsv(std::wstring_view text) {
    std::vector<std::vector<std::wstring>> rows;
    std::vector<std::wstring> row;
    std::wstring field;
    bool quoted = false;
    bool any = false;
    if (!text.empty() && text[0] == 0xFEFF) text.remove_prefix(1);
    for (size_t i = 0; i < text.size(); ++i) {
        const wchar_t c = text[i];
        if (quoted) {
            if (c == L'"' && i + 1 < text.size() && text[i + 1] == L'"') {
                field += L'"';
                ++i;
            } else if (c == L'"') {
                quoted = false;
            } else {
                field += c;
            }
        } else if (c == L'"') {
            quoted = true;
            any = true;
        } else if (c == L',') {
            row.push_back(std::move(field));
            field.clear();
            any = true;
        } else if (c == L'\r' || c == L'\n') {
            if (c == L'\r' && i + 1 < text.size() && text[i + 1] == L'\n') ++i;
            if (any || !field.empty()) {
                row.push_back(std::move(field));
                rows.push_back(std::move(row));
            }
            row.clear();
            field.clear();
            any = false;
        } else {
            field += c;
            any = true;
        }
    }
    if (any || !field.empty()) {
        row.push_back(std::move(field));
        rows.push_back(std::move(row));
    }
    return rows;
}

bool ImportBrowserCsv(std::wstring_view text, std::vector<Entry>& entries, CsvLeftovers* leftovers) {
    CsvLeftovers left;
    if (leftovers) *leftovers = {};
    auto rows = ParseCsv(text);
    if (rows.empty()) return false;
    int name = -1, url = -1, user = -1, pass = -1, note = -1;
    std::vector<bool> ignorable(rows[0].size());
    for (int i = 0; i < static_cast<int>(rows[0].size()); ++i) {
        const std::wstring column = Lower(Trim(rows[0][i]));
        int* target = nullptr;
        if (column == L"name" || column == L"title") target = &name;
        else if (column == L"url" || column == L"origin" || column == L"website") target = &url;
        else if (column == L"username" || column == L"login") target = &user;
        else if (column == L"password") target = &pass;
        else if (column == L"note" || column == L"notes") target = &note;
        // Of two columns for the same thing the first is used; the other is left over.
        if (target && *target < 0) {
            *target = i;
            ignorable[i] = true;
        } else {
            ignorable[i] = IsBrowserMetadata(column);
        }
    }
    // The rows hold copies of every password.
    const auto wipe = [&rows] {
        for (auto& row : rows) {
            for (auto& field : row) Wipe(field);
        }
    };
    if (pass < 0) {
        wipe();
        return false;
    }
    const auto cell = [](const std::vector<std::wstring>& row, int index) {
        return index >= 0 && index < static_cast<int>(row.size()) ? row[index] : std::wstring();
    };
    // Cells past the header count as one more column, without a name.
    std::vector<bool> leftover(rows[0].size() + 1);
    for (size_t r = 1; r < rows.size(); ++r) {
        for (size_t i = 0; i < rows[r].size(); ++i) {
            const size_t column = std::min(i, rows[0].size());
            if (!rows[r][i].empty() && (column == rows[0].size() || !ignorable[column])) leftover[column] = true;
        }
        Entry e;
        e.name = cell(rows[r], name);
        e.url = cell(rows[r], url);
        e.username = cell(rows[r], user);
        e.password = cell(rows[r], pass);
        e.notes = cell(rows[r], note);
        if (e.password.empty() && e.username.empty() && e.notes.empty()) {
            const bool blank = std::all_of(rows[r].begin(), rows[r].end(), [](const std::wstring& field) { return field.empty(); });
            if (!blank) ++left.rows;
            continue;
        }
        if (e.name.empty()) e.name = e.url;
        entries.push_back(std::move(e));
    }
    for (size_t i = 0; i < leftover.size(); ++i) {
        if (!leftover[i]) continue;
        const std::wstring column = i < rows[0].size() ? Trim(rows[0][i]) : L"";
        left.columns.push_back(column.empty() ? L"(no name)" : column);
    }
    wipe();
    if (leftovers) *leftovers = std::move(left);
    return true;
}

MergeResult MergeEntries(std::vector<Entry>& vault, std::vector<Entry>& imported, int64_t now) {
    using Fields = std::array<std::wstring, 5>;
    // The line breaks of a note depend on where it was written.
    const auto fields = [](const Entry& e) { return Fields{e.name, e.url, e.username, e.password, ToUnixLineBreaks(e.notes)}; };
    std::set<Fields> existing;
    for (const Entry& e : vault) existing.insert(fields(e));
    MergeResult result;
    for (Entry& e : imported) {
        if (!existing.insert(fields(e)).second) {
            ++result.duplicates;
            e.Wipe();
            continue;
        }
        e.created = e.modified = now;
        vault.push_back(std::move(e));
        ++result.added;
    }
    imported.clear();
    // The set holds copies of every password: wipe them before freeing.
    while (!existing.empty()) {
        auto node = existing.extract(existing.begin());
        for (std::wstring& field : node.value()) Wipe(field);
    }
    return result;
}

std::wstring ExportBrowserCsv(const std::vector<Entry>& entries) {
    std::wstring csv = L"name,url,username,password,note\r\n";
    for (const Entry& e : entries) {
        csv += Quote(e.name) + L',' + Quote(e.url) + L',' + Quote(e.username) + L',' + Quote(e.password) + L',' + Quote(e.notes) + L"\r\n";
    }
    return csv;
}

}  // namespace obex
