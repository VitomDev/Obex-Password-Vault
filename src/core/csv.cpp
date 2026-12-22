#include "core/csv.h"

#include "core/crypto.h"
#include "core/text.h"

#include <algorithm>
#include <cstdint>
#include <cwctype>
#include <set>
#include <tuple>

namespace obex {

namespace {

std::wstring Lower(std::wstring text) {
    for (wchar_t& c : text) c = static_cast<wchar_t>(towlower(c));
    return text;
}

void AppendQuoted(std::wstring& csv, const std::wstring& field) {
    const bool quoted = field.find_first_of(L",\"\r\n") != std::wstring::npos;
    if (quoted) csv += L'"';
    for (wchar_t c : field) {
        if (c == L'"') csv += c;
        csv += c;
    }
    if (quoted) csv += L'"';
}

// What Firefox adds on its own to every row. Anything else may be something the
// user typed or needs, so it isn't listed here.
bool IsBrowserMetadata(const std::wstring& column) {
    static constexpr const wchar_t* kColumns[] = {L"guid", L"formactionorigin", L"timecreated", L"timelastused", L"timepasswordchanged"};
    return std::find(std::begin(kColumns), std::end(kColumns), column) != std::end(kColumns);
}

// Column names of common password managers, safe to show.
bool IsKnownColumn(const std::wstring& column) {
    static constexpr const wchar_t* kColumns[] = {
        L"name", L"title", L"account", L"url", L"urls", L"origin", L"website", L"web site", L"username", L"login", L"login name", L"email",
        L"password", L"note", L"notes", L"comments", L"extra", L"totp", L"otp", L"otpauth", L"otpurl", L"otpsecret", L"2fa", L"authenticator",
        L"group", L"grouping", L"folder", L"category", L"tags", L"type", L"fields", L"custom fields", L"fav", L"favorite", L"archived",
        L"reprompt", L"icon", L"created", L"modified", L"last modified", L"httprealm", L"uuid", L"id", L"username2", L"username3",
        L"login_uri", L"login_username", L"login_password", L"login_totp"};
    return IsBrowserMetadata(column) || std::find(std::begin(kColumns), std::end(kColumns), column) != std::end(kColumns);
}

auto Fields(const Entry& e) { return std::tie(e.name, e.url, e.username, e.password, e.notes); }

// Compares entries in place, without copying any password.
struct FieldsLess {
    bool operator()(const Entry* a, const Entry* b) const { return Fields(*a) < Fields(*b); }
};
using EntrySet = std::set<const Entry*, FieldsLess>;

}  // namespace

CsvFile ParseCsv(std::wstring_view text) {
    enum class State { Start, Plain, Quoted, Closed };
    CsvFile file;
    std::vector<std::wstring> row;
    // One buffer for every field, wiped at the end: growing them would leave
    // pieces of passwords behind.
    std::wstring field;
    field.reserve(text.size());
    State state = State::Start;
    int line = 1, rowLine = 1, quoteLine = 0;
    if (!text.empty() && text[0] == 0xFEFF) text.remove_prefix(1);

    const auto odd = [&file, &line] {
        if (!file.oddLine) file.oddLine = line;
    };
    wchar_t style = 0;  // How rows end: '\n', '\r' or, for both, 'P'
    const auto endField = [&] {
        if (row.empty()) row.reserve(file.rows.empty() ? 16 : file.rows[0].size() + 1);
        row.emplace_back(field);
        field.clear();
        state = State::Start;
    };
    const auto endRow = [&] {
        if (!row.empty() || state != State::Start) {
            endField();
            file.rows.push_back(std::move(row));
            file.lines.push_back(rowLine);
            row = {};
        }
    };
    for (size_t i = 0; i < text.size() && !file.malformedLine; ++i) {
        const wchar_t c = text[i];
        const bool pair = c == L'\r' && i + 1 < text.size() && text[i + 1] == L'\n';
        const bool lineBreak = c == L'\n' || c == L'\r';
        if (state == State::Quoted) {
            if (c == L'"') {
                if (i + 1 < text.size() && text[i + 1] == L'"') {
                    field += c;
                    ++i;
                } else {
                    state = State::Closed;
                }
            } else {
                field += c;
                if (lineBreak && !pair) ++line;
            }
        } else if (c == L',') {
            endField();
        } else if (lineBreak) {
            const wchar_t ending = pair ? L'P' : c;
            if (style && ending != style) odd();
            style = ending;
            if (row.empty() && state == State::Start) odd();
            if (pair) ++i;
            endRow();
            rowLine = ++line;
        } else if (state == State::Closed) {
            file.malformedLine = line;
        } else if (state == State::Start && c == L'"') {
            state = State::Quoted;
            quoteLine = line;
        } else {
            if (c == L'"') odd();
            field += c;
            state = State::Plain;
        }
    }
    if (state == State::Quoted) file.malformedLine = quoteLine;
    if (!file.malformedLine) endRow();
    field.resize(field.capacity());
    Wipe(field);
    if (file.malformedLine) {
        for (std::wstring& value : row) Wipe(value);
        for (auto& values : file.rows) {
            for (std::wstring& value : values) Wipe(value);
        }
        file.rows.clear();
        file.lines.clear();
    }
    return file;
}

bool ImportBrowserCsv(std::wstring_view text, std::vector<Entry>& entries, CsvReport* report) {
    CsvReport result;
    CsvFile file = ParseCsv(text);
    auto& rows = file.rows;
    // The rows hold copies of every password.
    const auto finish = [&](bool ok) {
        for (auto& row : rows) {
            for (std::wstring& value : row) Wipe(value);
        }
        if (report) *report = std::move(result);
        return ok;
    };
    result.malformedLine = file.malformedLine;
    result.doubtfulLine = file.oddLine;
    if (rows.empty()) return finish(false);

    const size_t width = rows[0].size();
    size_t name = SIZE_MAX, url = SIZE_MAX, user = SIZE_MAX, pass = SIZE_MAX, note = SIZE_MAX;
    std::vector<bool> imported(width), ignorable(width), leftover(width + 1);
    for (size_t i = 0; i < width; ++i) {
        const std::wstring column = Lower(Trim(rows[0][i]));
        size_t* target = nullptr;
        if (column == L"name" || column == L"title") target = &name;
        else if (column == L"url" || column == L"origin" || column == L"website") target = &url;
        else if (column == L"username" || column == L"login") target = &user;
        else if (column == L"password") target = &pass;
        else if (column == L"note" || column == L"notes") target = &note;
        // Of two columns for the same thing the first is used; the other is left over.
        if (target && *target == SIZE_MAX) {
            *target = i;
            imported[i] = true;
        }
        ignorable[i] = imported[i] || IsBrowserMetadata(column);
        // An unknown name may be a value, if this isn't really a header.
        if (!column.empty() && !IsKnownColumn(column)) leftover[i] = true;
    }
    // A lone "password" may well be somebody's password in a file without header.
    if (pass == SIZE_MAX || std::count(imported.begin(), imported.end(), true) < 2) return finish(false);

    const auto value = [](const std::vector<std::wstring>& row, size_t index) {
        return index < row.size() ? std::wstring_view(row[index]) : std::wstring_view();
    };
    ReserveEntries(entries, entries.size() + rows.size());
    for (size_t r = 1; r < rows.size(); ++r) {
        const auto& row = rows[r];
        if (row.size() != width && (!result.doubtfulLine || file.lines[r] < result.doubtfulLine)) result.doubtfulLine = file.lines[r];
        for (size_t i = 0; i < row.size(); ++i) {
            const size_t column = std::min(i, width);
            if (!row[i].empty() && (column == width || !ignorable[column])) leftover[column] = true;
        }
        if (value(row, user).empty() && value(row, pass).empty() && value(row, note).empty()) {
            if (!std::all_of(row.begin(), row.end(), [](const std::wstring& v) { return v.empty(); })) ++result.emptyRows;
            continue;
        }
        Entry& e = entries.emplace_back();
        e.url = value(row, url);
        e.name = value(row, name).empty() ? value(row, url) : value(row, name);
        e.username = value(row, user);
        e.password = value(row, pass);
        e.notes = value(row, note);
    }
    for (size_t i = 0; i <= width; ++i) {
        if (!leftover[i]) continue;
        const std::wstring column = i < width ? Trim(rows[0][i]) : L"";
        result.columns.push_back(IsKnownColumn(Lower(column)) ? L"“" + column + L"”" : L"column " + std::to_wstring(i + 1));
    }
    return finish(true);
}

MergeResult MergeEntries(std::vector<Entry>& vault, const std::vector<Entry>& imported, int64_t now) {
    ReserveEntries(vault, vault.size() + imported.size());  // Keeps the pointers below valid.
    EntrySet existing;
    for (const Entry& e : vault) existing.insert(&e);
    MergeResult result;
    for (const Entry& e : imported) {
        if (!existing.insert(&e).second) {
            ++result.duplicates;
            continue;
        }
        vault.push_back(e);
        vault.back().created = vault.back().modified = now;
        ++result.added;
    }
    return result;
}

bool ContainsAll(const std::vector<Entry>& saved, const std::vector<Entry>& imported) {
    EntrySet existing;
    for (const Entry& e : saved) existing.insert(&e);
    return std::all_of(imported.begin(), imported.end(), [&existing](const Entry& e) { return existing.contains(&e); });
}

std::wstring ExportBrowserCsv(const std::vector<Entry>& entries) {
    // Room for the worst case, so that growing doesn't leave copies behind.
    size_t room = 64;
    for (const Entry& e : entries) {
        room += 16 + 2 * (e.name.size() + e.url.size() + e.username.size() + e.password.size() + e.notes.size());
    }
    std::wstring csv;
    csv.reserve(room);
    csv += L"name,url,username,password,note\r\n";
    for (const Entry& e : entries) {
        for (const std::wstring* field : {&e.name, &e.url, &e.username, &e.password}) {
            AppendQuoted(csv, *field);
            csv += L',';
        }
        AppendQuoted(csv, e.notes);
        csv += L"\r\n";
    }
    return csv;
}

}  // namespace obex
