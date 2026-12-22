#pragma once

#include "core/crypto.h"
#include "core/generator.h"
#include "core/hotkey.h"

#include <windows.h>

#include <string>

namespace obex {

// Registry locations. The installer and the tests rely on these names.
inline constexpr wchar_t kSettingsKey[] = L"Software\\Obex Password Vault";
inline constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
inline constexpr wchar_t kRunValue[] = L"Obex Password Vault";
inline constexpr wchar_t kStartupApprovedKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";

// The settings key, or the one in OBEX_SETTINGS_KEY when testing.
const wchar_t* SettingsKey();

// Reminders for the next unlock, kept if Obex or Windows closes. They only say
// that something happened, and to which vault (VaultMarks); no names, codes or
// passwords.
inline constexpr DWORD kNoticeCode = 1;  // A new recovery code was shown and not confirmed
inline constexpr DWORD kNoticeLost = 2;  // A password or a change couldn't be saved
struct Notices {
    DWORD flags = 0;
    Bytes code;  // VaultMarks::recovery when the code was shown
    Bytes lost;  // VaultMarks::file when something was lost
    bool operator==(const Notices&) const = default;
};
// A mark that can't be read is empty.
Notices LoadNotices(const wchar_t* keyPath = SettingsKey());
bool SaveNotices(const Notices& notices, const wchar_t* keyPath = SettingsKey());

// Whether a notice is about the vault as it is now. The registry can keep an
// old one after a power cut, and the vault can be a new or a restored one.
enum class NoticeMatch { Same, Other, Unknown };
NoticeMatch MatchNotice(const Bytes& kept, const Bytes& now);

struct Settings {
    Hotkey openHotkey{MOD_CONTROL | MOD_ALT, 'O'};
    int autoLockMinutes = 15;  // 0: never
    bool lockWithWindows = true;
    bool hello = true;
    int masterEveryDays = 7;
    GeneratorOptions generator;
    int generatorCount = 5;

    // `keyPath` is relative to HKEY_CURRENT_USER; tests use a scratch key.
    static Settings Load(const wchar_t* keyPath = SettingsKey());
    bool Save(const wchar_t* keyPath = SettingsKey()) const;
};

// "Start with Windows" is the presence of Obex's value in the per-user Run
// key, so Settings always shows the real state.
bool IsAutostartEnabled(const wchar_t* valueName = kRunValue);
bool SetAutostartEnabled(bool enabled, const std::wstring& exePath, const wchar_t* valueName = kRunValue);

std::wstring AutostartCommand(const std::wstring& exePath);

}  // namespace obex
