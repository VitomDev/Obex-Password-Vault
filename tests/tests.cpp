// Obex's automated tests: a minimal runner without dependencies.
//
//   ObexTests.exe

#include "core/crypto.h"
#include "core/csv.h"
#include "core/files.h"
#include "core/generator.h"
#include "core/hello.h"
#include "core/settings.h"
#include "core/text.h"
#include "core/vault.h"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using namespace obex;
namespace fs = std::filesystem;

namespace {

struct TestCase {
    const char* name;
    std::function<void()> run;
};

std::vector<TestCase>& Tests() {
    static std::vector<TestCase> tests;
    return tests;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> run) { Tests().push_back({name, std::move(run)}); }
};

struct Failure {
    std::string message;
};

#define TEST(name)                                  \
    static void name();                             \
    static Registrar name##_registrar(#name, name); \
    static void name()

#define CHECK(condition)                                                                              \
    do {                                                                                              \
        if (!(condition)) throw Failure{std::string(#condition) + " (line " + std::to_string(__LINE__) + ")"}; \
    } while (false)

Bytes Ascii(const char* text) { return Bytes(text, text + strlen(text)); }

fs::path ScratchDir() {
    const fs::path dir = fs::temp_directory_path() / L"ObexTests";
    std::error_code error;
    fs::remove_all(dir, error);
    fs::create_directories(dir);
    return dir;
}

Bytes ReadAll(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return Bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

// A vault written by Obex 1.0.3. Master password "fixture master 103",
// recovery code K7QM-2XRP-9WFD-ABCD-EFGH-JKMN. Never regenerate it: it checks
// that vaults people already have keep opening.
constexpr uint8_t kVault103[] = {
    0x4f, 0x42, 0x45, 0x58, 0x01, 0x00, 0x00, 0x00, 0xc0, 0x27, 0x09, 0x00, 0x3a, 0xed, 0x47, 0xb3, 0x3a, 0xb5, 0x80, 0x51,
    0x5d, 0x92, 0x2e, 0x96, 0x0c, 0xd2, 0xc6, 0xb8, 0x37, 0xb0, 0x73, 0x59, 0xa3, 0xd2, 0xc0, 0xdd, 0xb1, 0x41, 0x4d, 0x5e,
    0x49, 0xaf, 0x99, 0x71, 0x61, 0x93, 0xc9, 0xce, 0x7e, 0xcb, 0x0b, 0x51, 0x83, 0xd7, 0xf2, 0x72, 0xe1, 0xe4, 0xc2, 0x1b,
    0x1c, 0x69, 0x2e, 0x61, 0xd2, 0x3c, 0xea, 0xee, 0x27, 0xe8, 0x8b, 0xd6, 0x9e, 0x69, 0x77, 0x39, 0xd3, 0xf8, 0xc6, 0xfd,
    0x03, 0xbb, 0x96, 0x89, 0x24, 0x80, 0xb3, 0x35, 0xc0, 0x27, 0x09, 0x00, 0x41, 0xe4, 0xdc, 0xda, 0xcc, 0x91, 0x56, 0x0c,
    0x05, 0x82, 0x7a, 0xee, 0xf3, 0x0c, 0x77, 0x2b, 0x32, 0xa0, 0x75, 0xeb, 0x2a, 0xae, 0x45, 0x2f, 0x84, 0xf4, 0x83, 0x51,
    0xcf, 0x23, 0xbc, 0x19, 0xe4, 0x18, 0x08, 0x9d, 0x56, 0x73, 0x0f, 0x66, 0x75, 0x11, 0xcf, 0xf9, 0x17, 0xc7, 0x36, 0x4c,
    0x10, 0xeb, 0x18, 0x09, 0x84, 0xdd, 0x08, 0x27, 0x00, 0x40, 0x7f, 0xaa, 0x3f, 0x33, 0x3f, 0xe3, 0x38, 0x9e, 0x02, 0x89,
    0x01, 0xc8, 0x4f, 0x94, 0x85, 0x33, 0xee, 0xee, 0x91, 0xe9, 0x15, 0x15, 0x01, 0xb1, 0xb1, 0x5c, 0x60, 0xaf, 0xa8, 0x82,
    0xd5, 0x00, 0x00, 0x00, 0x2b, 0x42, 0xdc, 0xb8, 0xe7, 0x7d, 0xdf, 0x31, 0x2b, 0xd2, 0xb3, 0xc1, 0x26, 0xa0, 0x24, 0x17,
    0xe3, 0x61, 0xe6, 0x6a, 0x04, 0x72, 0xe4, 0x39, 0x2c, 0x82, 0xf0, 0x37, 0xc0, 0x85, 0x73, 0xaa, 0x27, 0xd1, 0x05, 0x0e,
    0xf0, 0x4b, 0x93, 0x24, 0x3b, 0xbc, 0x30, 0x1c, 0x4d, 0xcc, 0x86, 0xab, 0x09, 0xa6, 0xfd, 0xa4, 0x14, 0x81, 0x0e, 0x0d,
    0x0b, 0x86, 0xdb, 0x64, 0xbd, 0x1c, 0xb1, 0x0a, 0x2d, 0x51, 0xf0, 0x2e, 0xd2, 0x3a, 0xa7, 0x4c, 0xf9, 0x21, 0x29, 0x88,
    0xef, 0x4a, 0xa8, 0xfb, 0x76, 0xee, 0xeb, 0x2d, 0xad, 0x26, 0x1d, 0xc8, 0x00, 0xb5, 0xdc, 0xf5, 0x7f, 0xed, 0x4a, 0x4e,
    0x2f, 0xb6, 0x1c, 0x7f, 0xd6, 0x62, 0x8c, 0x52, 0xc2, 0x3f, 0x43, 0x10, 0x0a, 0x19, 0x0b, 0x48, 0xda, 0xa7, 0xe2, 0x91,
    0x2b, 0xd4, 0xb7, 0x1c, 0x90, 0x45, 0xfb, 0x32, 0x26, 0x8b, 0x1c, 0x3b, 0xc3, 0x08, 0x81, 0x8f, 0xc3, 0x4b, 0xdf, 0x96,
    0x28, 0xbb, 0x34, 0x4c, 0x1d, 0x15, 0xf7, 0x4f, 0x70, 0xc9, 0x7e, 0x42, 0xfa, 0x80, 0x96, 0xa6, 0xb6, 0x77, 0xa0, 0x76,
    0xc5, 0xe8, 0xd1, 0x12, 0x46, 0x85, 0x7d, 0x80, 0x6d, 0xed, 0x17, 0xae, 0x8e, 0xaf, 0x5c, 0x72, 0xb2, 0x0f, 0xe7, 0x9f,
    0xf6, 0xe4, 0xae, 0x77, 0x5e, 0x56, 0x42, 0x4e, 0x7d, 0x1c, 0x6a, 0xe6, 0x2b, 0x60, 0x94, 0x8a, 0x43, 0xf0, 0x20, 0xbf,
    0x1e, 0xcd, 0x5e, 0xc0, 0x43, 0x9a, 0x0c, 0x6a, 0x2b, 0x42, 0xc2, 0x20, 0xf4, 0xc4, 0x7f, 0x34, 0x8a,
};

}  // namespace

TEST(KnownHashes) {
    CHECK(ToHex(Hash(HashAlgorithm::Md5, Ascii("abc"))) == L"900150983cd24fb0d6963f7d28e17f72");
    CHECK(ToHex(Hash(HashAlgorithm::Sha1, Ascii("abc"))) == L"a9993e364706816aba3e25717850c26c9cd0d89d");
    CHECK(ToHex(Hash(HashAlgorithm::Sha256, Ascii("abc"))) ==
          L"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(ToHex(Hash(HashAlgorithm::Sha512, Ascii(""))).starts_with(L"cf83e1357eefb8bdf1542850d66d8007"));
}

TEST(Pbkdf2KnownVector) {
    // RFC 7914, section 11.
    const Bytes salt = Ascii("salt");
    const Key key = DeriveKey(L"passwd", salt, 1);
    CHECK(ToHex(key) == L"55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc");
}

TEST(RandomBelowBounds) {
    CHECK(RandomBelow(0) == 0);  // No value is in [0, 0); must not divide by zero.
    for (int i = 0; i < 1000; ++i) CHECK(RandomBelow(1) == 0);
    for (int i = 0; i < 1000; ++i) CHECK(RandomBelow(7) < 7);
}

TEST(AesGcmRoundTripAndTamper) {
    Key key{};
    RandomBytes(key);
    const Bytes nonce = RandomBytes(kNonceSize);
    const Bytes aad = Ascii("header");
    const Bytes plain = Ascii("hunter2 and more");
    Bytes sealed = Encrypt(key, nonce, aad, plain);
    CHECK(sealed.size() == plain.size() + kTagSize);
    auto opened = Decrypt(key, nonce, aad, sealed);
    CHECK(opened && *opened == plain);
    sealed[0] ^= 1;
    CHECK(!Decrypt(key, nonce, aad, sealed));
    sealed[0] ^= 1;
    CHECK(!Decrypt(key, nonce, Ascii("other"), sealed));
}

TEST(RecoveryCodeFormat) {
    const std::wstring code = NewRecoveryCode();
    CHECK(code.size() == kRecoveryGroups * 5 - 1);
    CHECK(code[4] == L'-');
    CHECK(code.find_first_of(L"01ILO") == std::wstring::npos);
    CHECK(NormalizeRecoveryCode(L" ab2c-DEF3 \r\n") == L"AB2CDEF3");
    CHECK(NewRecoveryCode() != code);
}

TEST(VaultCreateOpenRecover) {
    const fs::path dir = ScratchDir();
    const fs::path path = dir / L"vault.obex";
    const std::wstring code = NewRecoveryCode();
    {
        Vault vault;
        vault.Create(path, L"correct horse battery", code);
        vault.entries.push_back({L"GitHub", L"github.com", L"vitom", L"p@ss w0rd ñ 日本", L"line 1\nline 2", 1, 2});
        CHECK(vault.Save(dir / L"Backups"));
    }
    Vault vault;
    CHECK(vault.Open(path, L"wrong password") == Vault::Result::WrongSecret);
    CHECK(vault.Open(path, L"correct horse battery") == Vault::Result::Ok);
    CHECK(vault.entries.size() == 1);
    CHECK(vault.entries[0].password == L"p@ss w0rd ñ 日本");
    CHECK(vault.entries[0].notes == L"line 1\nline 2");
    const Key key = vault.key();
    vault.Close();
    CHECK(vault.entries.empty());

    // Lower case and without dashes works too.
    std::wstring typed = code;
    for (wchar_t& c : typed) c = static_cast<wchar_t>(towlower(c));
    CHECK(vault.OpenWithRecoveryCode(path, typed) == Vault::Result::Ok);
    CHECK(vault.OpenWithRecoveryCode(path, NewRecoveryCode()) == Vault::Result::WrongSecret);
    CHECK(vault.OpenWithKey(path, key) == Vault::Result::Ok);
    Key wrongKey = key;
    wrongKey[0] ^= 1;
    CHECK(vault.OpenWithKey(path, wrongKey) == Vault::Result::WrongSecret);
    CHECK(vault.Open(dir / L"missing.obex", L"x") == Vault::Result::Missing);
}

TEST(VaultChangeSecretsKeepsKey) {
    const fs::path dir = ScratchDir();
    const fs::path path = dir / L"vault.obex";
    Vault vault;
    vault.Create(path, L"first password", L"AAAA-BBBB-CCCC-DDDD-EEEE-FFFF");
    CHECK(vault.Save());
    const Key key = vault.key();
    CHECK(vault.CheckMaster(L"first password"));
    CHECK(!vault.CheckMaster(L"second password"));
    vault.SetMaster(L"second password");
    vault.SetRecoveryCode(L"GGGG-HHHH-JJJJ-KKKK-MMMM-NNNN");
    CHECK(vault.Save());
    vault.Close();
    CHECK(vault.Open(path, L"first password") == Vault::Result::WrongSecret);
    CHECK(vault.Open(path, L"second password") == Vault::Result::Ok);
    CHECK(vault.key() == key);
    CHECK(vault.OpenWithRecoveryCode(path, L"AAAA-BBBB-CCCC-DDDD-EEEE-FFFF") == Vault::Result::WrongSecret);
    CHECK(vault.OpenWithRecoveryCode(path, L"gggghhhhjjjjkkkkmmmmnnnn") == Vault::Result::Ok);
}

TEST(VaultDetectsTampering) {
    const fs::path dir = ScratchDir();
    const fs::path path = dir / L"vault.obex";
    {
        Vault vault;
        vault.Create(path, L"tamper test 123", NewRecoveryCode());
        vault.entries.push_back({L"Site", L"", L"user", L"secret", L"", 0, 0});
        CHECK(vault.Save());
    }
    std::fstream file(path, std::ios::in | std::ios::out | std::ios::binary);
    file.seekp(-5, std::ios::end);
    file.put('\x42');
    file.close();
    Vault vault;
    CHECK(vault.Open(path, L"tamper test 123") == Vault::Result::Damaged);
    std::ofstream(path, std::ios::binary | std::ios::trunc) << "not a vault";
    CHECK(vault.Open(path, L"tamper test 123") == Vault::Result::Damaged);
}

TEST(ExistingVaultStillOpens) {
    const fs::path path = ScratchDir() / L"vault.obex";
    const Bytes original(std::begin(kVault103), std::end(kVault103));
    CHECK(WriteFileFlushed(path, original));
    const auto check = [](const Vault& vault) {
        CHECK(vault.entries.size() == 3);
        const Entry& e = vault.entries[0];
        CHECK(e.name == L"GitHub" && e.url == L"https://github.com" && e.username == L"vitom");
        CHECK(e.password == L"p@ss w\u00f1 \u65e5\u672c" && e.notes == L"line 1\nline 2");
        CHECK(e.created == 1700000000 && e.modified == 1700000001);
        CHECK(vault.entries[2].name == L"Twin" && vault.entries[2].password == L"same");
    };
    Vault vault;
    CHECK(vault.Open(path, L"fixture master 103") == Vault::Result::Ok);
    check(vault);
    const Key key = vault.key();
    CHECK(vault.OpenWithRecoveryCode(path, L"k7qm2xrp9wfdabcdefghjkmn") == Vault::Result::Ok);
    check(vault);
    CHECK(vault.OpenWithKey(path, key) == Vault::Result::Ok);
    CHECK(ReadAll(path) == original);  // Opening never writes.

    // Saved without changes, only the nonce and the encrypted data differ.
    CHECK(vault.Save());
    const Bytes saved = ReadAll(path);
    const size_t header = 8 + 2 * (4 + 16 + kNonceSize + 48);
    CHECK(saved.size() == original.size());
    CHECK(std::equal(saved.begin(), saved.begin() + header, original.begin()));
    CHECK(vault.Open(path, L"fixture master 103") == Vault::Result::Ok);
    check(vault);
}

TEST(FailedSaveKeepsTheOldFile) {
    const fs::path path = ScratchDir() / L"vault.obex";
    Vault vault;
    vault.Create(path, L"failed save 123", NewRecoveryCode());
    vault.entries.push_back({L"Kept", L"", L"", L"one", L"", 0, 0});
    CHECK(vault.Save());
    CHECK(!fs::exists(path.wstring() + L".tmp"));
    const Bytes before = ReadAll(path);
    // A folder in the place of the temporary file makes writing it fail.
    fs::create_directories(path.wstring() + L".tmp");
    vault.entries.push_back({L"Lost", L"", L"", L"two", L"", 0, 0});
    CHECK(!vault.Save());
    CHECK(ReadAll(path) == before);
    fs::remove(path.wstring() + L".tmp");
    CHECK(vault.Save());
    CHECK(vault.Open(path, L"failed save 123") == Vault::Result::Ok);
    CHECK(vault.entries.size() == 2);
}

TEST(FailedSecretChangeKeepsTheOldSecret) {
    const fs::path path = ScratchDir() / L"vault.obex";
    const fs::path blocker = path.wstring() + L".tmp";
    Vault vault;
    vault.Create(path, L"first password", L"AAAA-BBBB-CCCC-DDDD-EEEE-FFFF");
    CHECK(vault.Save());
    fs::create_directories(blocker);  // Makes every save fail.
    CHECK(!vault.ChangeMaster(L"second password"));
    CHECK(vault.CheckMaster(L"first password") && !vault.CheckMaster(L"second password"));
    CHECK(!vault.ChangeRecoveryCode(L"GGGG-HHHH-JJJJ-KKKK-MMMM-NNNN"));

    // A later save must not bring the failed changes in.
    fs::remove(blocker);
    vault.entries.push_back({L"Later", L"", L"", L"x", L"", 0, 0});
    CHECK(vault.Save());
    CHECK(vault.Open(path, L"second password") == Vault::Result::WrongSecret);
    CHECK(vault.OpenWithRecoveryCode(path, L"GGGG-HHHH-JJJJ-KKKK-MMMM-NNNN") == Vault::Result::WrongSecret);
    CHECK(vault.OpenWithRecoveryCode(path, L"AAAA-BBBB-CCCC-DDDD-EEEE-FFFF") == Vault::Result::Ok);
    CHECK(vault.Open(path, L"first password") == Vault::Result::Ok);
    CHECK(vault.entries.size() == 1);

    // Trying again works.
    CHECK(vault.ChangeMaster(L"second password"));
    CHECK(vault.ChangeRecoveryCode(L"GGGG-HHHH-JJJJ-KKKK-MMMM-NNNN"));
    CHECK(vault.Open(path, L"second password") == Vault::Result::Ok);
    CHECK(vault.OpenWithRecoveryCode(path, L"GGGG-HHHH-JJJJ-KKKK-MMMM-NNNN") == Vault::Result::Ok);
}

TEST(FlushedFileWrites) {
    const fs::path dir = ScratchDir();
    const fs::path path = dir / L"file.bin";
    const Bytes big = RandomBytes((1 << 20) * 2 + 7);  // More than one chunk.
    CHECK(WriteFileFlushed(path, big));
    CHECK(ReadAll(path) == big);
    CHECK(WriteFileFlushed(path, std::string_view("short")));  // Replaces, doesn't append.
    CHECK(ReadAll(path) == Ascii("short"));
    CHECK(WriteFileFlushed(path, std::string_view()));
    CHECK(fs::exists(path) && fs::file_size(path) == 0);
    CHECK(!WriteFileFlushed(dir / L"no such folder" / L"file.bin", big));
    CHECK(!WriteFileFlushed(dir, big));
    // A file somebody else has locked isn't touched and isn't reported as saved.
    CHECK(WriteFileFlushed(path, std::string_view("locked")));
    HANDLE lock = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(lock != INVALID_HANDLE_VALUE);
    const bool written = WriteFileFlushed(path, std::string_view("other"));
    CloseHandle(lock);
    CHECK(!written);
    CHECK(ReadAll(path) == Ascii("locked"));
}

TEST(VaultRejectsHugeIterations) {
    const fs::path path = ScratchDir() / L"vault.obex";
    const size_t wrapSize = 4 + 16 + kNonceSize + 48;
    for (const size_t at : {size_t{8}, 8 + wrapSize}) {  // Master and recovery wrap.
        for (const uint32_t iterations : {0u, Vault::kMaxIterations + 1, 0xFFFFFFFFu}) {
            Bytes file(std::begin(kVault103), std::end(kVault103));
            uint32_t written = 0;
            std::memcpy(&written, file.data() + at, 4);
            CHECK(written == Vault::kIterations);
            std::memcpy(file.data() + at, &iterations, 4);
            CHECK(WriteFileFlushed(path, file));
            Vault vault;
            CHECK(vault.Open(path, L"fixture master 103") == Vault::Result::Damaged);
        }
    }
}

TEST(PlainRelativeNames) {
    for (const wchar_t* name : {L"setup.exe", L"my file.zip", L"sub/setup.exe", L"sub\\deep\\a.bin", L"./setup.exe", L".hidden", L"a..b", L"..a"}) {
        CHECK(IsPlainRelativeName(name));
    }
    for (const wchar_t* name : {L"", L"..", L"../x", L"..\\x", L"sub/../../x", L"sub\\..", L".. /x", L"... /x", L"C:\\x", L"C:x", L"c:/x", L"\\x",
                                L"/x", L"\\\\server\\share\\x", L"//server/share/x", L"\\\\?\\C:\\x", L"\\\\.\\pipe\\x", L"x:stream", L"sub/"}) {
        CHECK(!IsPlainRelativeName(name));
    }
}

TEST(BackupsKeepOnePerDay) {
    const fs::path dir = ScratchDir();
    const fs::path path = dir / L"vault.obex";
    const fs::path backups = dir / L"Backups";
    fs::create_directories(backups);
    for (int day = 1; day <= 6; ++day) std::ofstream(backups / (L"vault-2020-01-0" + std::to_wstring(day) + L".obex")) << "old";
    Vault vault;
    vault.Create(path, L"backup test 123", NewRecoveryCode());
    CHECK(vault.Save(backups, 5));  // No previous file: nothing to back up yet.
    CHECK(vault.Save(backups, 5));
    CHECK(vault.Save(backups, 5));
    int count = 0;
    bool oldestGone = true;
    for (const auto& item : fs::directory_iterator(backups)) {
        ++count;
        if (item.path().filename() == L"vault-2020-01-01.obex") oldestGone = false;
    }
    CHECK(count == 5);
    CHECK(oldestGone);
}

TEST(EntriesSerialization) {
    std::vector<Entry> entries{{L"a", L"b", L"c", L"d", L"e", 10, 20}, {L"", L"", L"", L"", L"", 0, 0}};
    const Bytes data = SerializeEntries(entries);
    std::vector<Entry> parsed;
    CHECK(ParseEntries(data, parsed));
    CHECK(parsed.size() == 2 && parsed[0].notes == L"e" && parsed[0].modified == 20);
    CHECK(!ParseEntries(std::span(data).first(data.size() - 1), parsed));
}

TEST(EntryIdentity) {
    // Three equal entries: only the id tells them apart.
    std::vector<Entry> entries{{L"Twin", L"", L"u", L"p", L"", 1, 1}, {L"Twin", L"", L"u", L"p", L"", 1, 1}, {L"Twin", L"", L"u", L"p", L"", 1, 1}};
    const uint64_t id = entries[1].id;
    CHECK(id != 0 && entries[0].id != id && entries[2].id != id && entries[0].id != entries[2].id);
    const Entry copy = entries[1];
    CHECK(copy.id == id);  // Editing works on a copy that is moved back.

    // An import and a quick save while a dialog is open or an edit is going on.
    entries[1].notes = L"mine";
    for (int i = 0; i < 100; ++i) entries.push_back({L"Entry " + std::to_wstring(i), L"", L"", L"", L"", 0, 0});
    std::stable_sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.name < b.name; });
    Entry* found = FindEntry(entries, id);
    CHECK(found && found->notes == L"mine");
    entries.erase(entries.begin() + (found - entries.data()));
    CHECK(entries.size() == 102);
    CHECK(!FindEntry(entries, id));
    CHECK(std::count_if(entries.begin(), entries.end(), [](const Entry& e) { return e.name == L"Twin" && e.password == L"p"; }) == 2);

    // Not in the file, and a vault opened again never matches an old id.
    CHECK(!FindEntry(entries, 0));
    std::vector<Entry> parsed;
    CHECK(ParseEntries(SerializeEntries(entries), parsed));
    CHECK(parsed.size() == entries.size() && !FindEntry(parsed, entries[0].id));
    CHECK(SerializeEntries(parsed) == SerializeEntries(entries));
}

TEST(StrictDecoding) {
    using namespace std::string_view_literals;
    CHECK(DecodeStrict("") == L"");
    CHECK(DecodeStrict("a\xC3\xB1") == L"a\u00f1");
    CHECK(DecodeStrict("\xEF\xBB\xBF" "a") == L"a");
    CHECK(DecodeStrict("\xF0\x9F\x94\x91") == L"\U0001F511");
    CHECK(DecodeStrict("\xEF\xBF\xBD") == L"\ufffd");  // Really in the file, not a replacement.
    CHECK(DecodeStrict("\xFF\xFE" "a\0\xF1\0"sv) == L"a\u00f1");
    CHECK(DecodeStrict("\xFE\xFF" "\0a\0\xF1"sv) == L"a\u00f1");
    CHECK(DecodeStrict("\xFF\xFE\x3D\xD8\x11\xDD"sv) == L"\U0001F511");
    for (const std::string_view bad : {"contrase\xF1" "a"sv, "\x80"sv, "\xC3"sv, "\xC0\xAF"sv, "\xED\xA0\x80"sv, "a\0b"sv, "a\0b\0"sv,
                                       "\xFF\xFE" "a"sv, "\xFF\xFE\x3D\xD8"sv, "\xFF\xFE\x3D\xD8" "a\0"sv, "\xFF\xFE\x11\xDD"sv,
                                       "\xFF\xFE\0\0"sv, "\xFF\xFE\0\0a\0\0\0"sv}) {
        CHECK(!DecodeStrict(bad));
    }
}

TEST(CsvParsing) {
    using Row = std::vector<std::wstring>;
    const CsvFile file = ParseCsv(L"﻿a,\"b,c\",\"d \"\"q\"\"\"\r\n\"multi\nline\",,x\n\nlast,\"\"");
    CHECK(!file.malformedLine && file.oddLine == 3);
    CHECK((file.rows == std::vector<Row>{{L"a", L"b,c", L"d \"q\""}, {L"multi\nline", L"", L"x"}, {L"last", L""}}));
    CHECK((file.lines == std::vector<int>{1, 2, 5}));

    CHECK(!ParseCsv(L"a,b\r\n\"c\nd\",e\r\n").oddLine);
    CHECK(ParseCsv(L"a,b\nc,d\n\n").oddLine == 3);     // A blank line at the end.
    CHECK(ParseCsv(L"a,b\nc,d\r\ne,f\n").oddLine == 2);  // Is the "\r" part of "d"?

    // A quote opens a field only at its start; elsewhere it's text.
    const CsvFile stray = ParseCsv(L"h\nab\"cd,x\nq\"r,\" y\"\n \"z\"");
    CHECK((stray.rows == std::vector<Row>{{L"h"}, {L"ab\"cd", L"x"}, {L"q\"r", L" y"}, {L" \"z\""}}));
    CHECK(stray.oddLine == 2 && !stray.malformedLine);

    const auto malformed = [](const wchar_t* text) {
        const CsvFile bad = ParseCsv(text);
        CHECK(bad.malformedLine == 0 || (bad.rows.empty() && bad.lines.empty()));
        return bad.malformedLine;
    };
    CHECK(malformed(L"a\nb,\"c\"d\n") == 2);       // Text after the closing quote.
    CHECK(malformed(L"a\nb,\"c\" ,d\n") == 2);
    CHECK(malformed(L"a\n\"b\nc\nd\n") == 2);      // Never closed: where it opened.
    CHECK(malformed(L"a\n\"b\r\nc\"\r\n\"") == 4);
    CHECK(malformed(L"\"a\"\r\n\"b\"") == 0);
    CHECK(ParseCsv(L"").rows.empty() && ParseCsv(L"\r\n\n").rows.empty());
}

TEST(ChromeImportExport) {
    std::vector<Entry> entries;
    CHECK(ImportBrowserCsv(L"name,url,username,password,note\n"
                           L"github.com,https://github.com/login,vitom,\"pa,ss\",\"my note\"\n"
                           L",https://example.com/,,only-password,\n"
                           L"empty,https://x.com,,,\n",
                           entries));
    CHECK(entries.size() == 2);
    CHECK(entries[0].name == L"github.com" && entries[0].password == L"pa,ss" && entries[0].notes == L"my note");
    CHECK(entries[1].name == L"https://example.com/");
    // Edge's older export puts the columns in another order.
    std::vector<Entry> edge;
    CHECK(ImportBrowserCsv(L"url,username,password,name\nhttps://a.com,u,p,A\n", edge));
    CHECK(edge.size() == 1 && edge[0].name == L"A" && edge[0].password == L"p");
    std::vector<Entry> none;
    CHECK(!ImportBrowserCsv(L"just,some,columns\n1,2,3\n", none));

    std::vector<Entry> again;
    CHECK(ImportBrowserCsv(ExportBrowserCsv(entries), again));
    CHECK(again.size() == 2 && again[0].password == L"pa,ss" && again[0].url == L"https://github.com/login");
}

TEST(ImportKeepsEveryNote) {
    std::vector<Entry> imported;
    CsvReport report;
    CHECK(ImportBrowserCsv(L"name,url,username,password,note\n"
                           L"A,u,x,p,\n"
                           L"A,u,x,p,PIN 9999\n"    // Only the note differs.
                           L"A,u,x,p,PIN 9999\n"    // An exact duplicate.
                           L"Card,,,,only a note\n"
                           L"Bare,https://b.com,,,\n"  // Nothing to keep, but not blank.
                           L",,,,\n",
                           imported, &report));
    CHECK(imported.size() == 4 && report.emptyRows == 1 && !report.doubtfulLine && report.columns.empty() && !report.Exact());
    CHECK(imported[3].name == L"Card" && imported[3].notes == L"only a note");

    std::vector<Entry> vault{{L"A", L"u", L"x", L"p", L"", 1, 1}, {L"Two", L"", L"", L"p", L"line 1\nline 2", 1, 1}};
    imported.push_back({L"Two", L"", L"", L"p", L"line 1\r\nline 2", 0, 0});  // Not exactly the same.
    CHECK(!ContainsAll(vault, imported));
    const MergeResult result = MergeEntries(vault, imported, 77);
    CHECK(result.added == 3 && result.duplicates == 2);
    CHECK(vault.size() == 5 && ContainsAll(vault, imported));
    CHECK(vault[0].modified == 1);
    CHECK(vault[2].notes == L"PIN 9999" && vault[2].password == L"p" && vault[2].modified == 77);
    CHECK(vault[3].name == L"Card" && vault[3].created == 77);
    std::vector<Entry> changed = vault;
    changed[2].notes += L" ";
    CHECK(!ContainsAll(changed, imported));

    // What Obex exports comes back as duplicates only.
    std::vector<Entry> again;
    CHECK(ImportBrowserCsv(ExportBrowserCsv(vault), again, &report));
    CHECK(report.Exact() && again.size() == 5);
    const MergeResult second = MergeEntries(vault, again, 88);
    CHECK(second.added == 0 && second.duplicates == 5 && vault.size() == 5);
}

TEST(ImportDoubts) {
    const auto read = [](const wchar_t* csv, bool ok = true) {
        std::vector<Entry> entries;
        CsvReport report;
        CHECK(ImportBrowserCsv(csv, entries, &report) == ok);
        CHECK(ok || entries.empty());
        return report;
    };
    CHECK(read(L"name,username,password\nA,u,\"p\"\"q\"\n").Exact());
    CHECK(read(L"name,username,password\nA,u,p\nB,u,p\"q\n").doubtfulLine == 3);
    CHECK(read(L"name,username,password\nA,u,p\nB,u\nC,u,p,\n").doubtfulLine == 3);  // Fewer and more values.
    CHECK(read(L"name,username,password\nA,u,p\"q\nB,u\n").doubtfulLine == 2);
    CHECK(read(L"name,username,password,note\nA,u,p,line 1\nline 2\n").doubtfulLine == 3);  // Unquoted line break.
    CHECK(read(L"name,username,password\nA,u,\"p\"x\n", false).malformedLine == 2);
    CHECK(read(L"name,username,password\nA,u,\"p\nB,u,p\n", false).malformedLine == 2);
}

TEST(ImportNamesColumnsLeftOut) {
    using Columns = std::vector<std::wstring>;
    const auto columns = [](const wchar_t* csv) {
        std::vector<Entry> entries;
        CsvReport report;
        CHECK(ImportBrowserCsv(csv, entries, &report));
        CHECK(!entries.empty() && entries[0].password == L"p" && report.emptyRows == 0);
        return report.columns;
    };
    // Browsers: nothing is lost, so the file can be deleted.
    CHECK(columns(L"name,url,username,password,note\nA,https://a.com,u,p,n\n").empty());
    CHECK(columns(L"\"url\",\"username\",\"password\",\"httpRealm\",\"formActionOrigin\",\"guid\",\"timeCreated\",\"timeLastUsed\",\"timePasswordChanged\"\n"
                  L"https://a.com,u,p,,https://a.com,{1},1,2,3\n").empty());
    // Safari, 1Password, KeePassXC, LastPass.
    CHECK(columns(L"Title,URL,Username,Password,Notes,OTPAuth\nA,a.com,u,p,n,otpauth://totp/x\n") == Columns{L"“OTPAuth”"});
    CHECK(columns(L"Title,Url,Username,Password,OTPAuth,Favorite,Archived,Tags,Notes\nA,a.com,u,p,otpauth://x,false,false,,n\n") ==
          (Columns{L"“OTPAuth”", L"“Favorite”", L"“Archived”"}));
    CHECK(columns(L"\"Group\",\"Title\",\"Username\",\"Password\",\"URL\",\"Notes\",\"TOTP\",\"Icon\",\"Last Modified\",\"Created\"\n"
                  L"Root,A,u,p,a.com,n,otpauth://x,0,2026,2025\n") ==
          (Columns{L"“Group”", L"“TOTP”", L"“Icon”", L"“Last Modified”", L"“Created”"}));
    CHECK(columns(L"url,username,password,totp,extra,name,grouping,fav\na.com,u,p,SECRET,my note,A,,0\n") ==
          (Columns{L"“totp”", L"“extra”", L"“fav”"}));
    // Unused columns don't matter; one value in any row does.
    CHECK(columns(L"name,username,password,totp\nA,u,p,\nB,u,p,\n").empty());
    CHECK(columns(L"name,username,password,totp\nA,u,p,\nB,u,p,SECRET\n") == Columns{L"“totp”"});
    // A second column for the same thing, one without a name, and extra values.
    CHECK(columns(L"name,url,website,username,password,\nA,a.com,b.com,u,p,x\n") == (Columns{L"“website”", L"column 6"}));
    CHECK(columns(L"name,username,password\nA,u,p,extra\n") == Columns{L"column 4"});
    // Text from the file is never shown, and counts even over an empty column.
    CHECK(columns(L"name,username,password,hunter2,s3cret!\nA,u,p,x,\n") == (Columns{L"column 4", L"column 5"}));

    std::vector<Entry> entries;
    CsvReport report;
    CHECK(ImportBrowserCsv(L"name,username,password,totp\nOnly 2FA,,,SECRET\n", entries, &report));
    CHECK(entries.empty() && report.emptyRows == 1 && report.columns == Columns{L"“totp”"});
    // Not imported at all: Bitwarden and KeePass 1 have other names, and in the
    // last one "password" is somebody's password.
    for (const wchar_t* other : {L"folder,favorite,type,name,notes,fields,reprompt,login_uri,login_username,login_password,login_totp\n,,login,A,,,0,a,u,p,S\n",
                                 L"\"Account\",\"Login Name\",\"Password\",\"Web Site\",\"Comments\"\nA,u,p,a.com,c\n",
                                 L"Bank,https://b.com,ana@x.com,password\nOther,https://c.com,ana@x.com,SECRET\n"}) {
        CHECK(!ImportBrowserCsv(other, entries, &report));
        CHECK(entries.empty() && report.columns.empty());
    }
}

// Random CSV files, some of them badly written: either every value arrives
// exactly as it was, or the report says there's a doubt and the file is kept.
TEST(ImportFuzz) {
    std::mt19937 random(20261222);  // Always the same files, so a failure can be repeated.
    const auto below = [&random](size_t bound) { return static_cast<size_t>(random() % bound); };
    const std::wstring pieces[] = {L"a", L"B", L"7", L" ", L",", L"\"", L"\"\"", L"\n", L"\r\n", L"\r", L"\t", L";", L"'", L"=", L"\\",
                                   L"\u00f1", L"\u20ac", L"\u65e5", L"\U0001F511", L"\ufeff", L"\ufffd", L"password"};
    const auto text = [&] {
        std::wstring value;
        for (size_t n = below(7); n > 0; --n) value += pieces[below(std::size(pieces))];
        return value;
    };
    const auto quote = [](const std::wstring& value) {
        std::wstring quoted = L"\"";
        for (wchar_t c : value) quoted += c == L'"' ? L"\"\"" : std::wstring(1, c);
        return quoted + L"\"";
    };
    const fs::path dir = ScratchDir();
    Vault vault;
    vault.Create(dir / L"vault.obex", L"fuzz password 123", NewRecoveryCode());
    int exact = 0, doubtful = 0, refused = 0;
    for (int round = 0; round < 4000; ++round) {
        std::vector<Entry> written(1 + below(4));
        for (Entry& e : written) e = {text(), text(), text(), text(), text(), 0, 0};
        const bool exported = below(3) == 0;
        bool looksQuoted = false;  // Badly written, but nobody could tell
        std::wstring csv;
        if (exported) {
            csv = ExportBrowserCsv(written);
        } else {
            // By hand: fields with and without quotes, and at most one defect a file.
            const size_t defect = below(8);
            const size_t badRow = below(written.size()), badField = below(5);
            const std::wstring lineBreak = below(2) ? L"\r\n" : L"\n";
            csv = L"name,url,username,password,note" + std::wstring(defect == 5 ? L",totp" : L"") + lineBreak;
            for (size_t r = 0; r < written.size(); ++r) {
                const Entry& e = written[r];
                const std::wstring* fields[] = {&e.name, &e.url, &e.username, &e.password, &e.notes};
                for (size_t f = 0; f < 5; ++f) {
                    const bool bad = r == badRow && f == badField;
                    if (f) csv += L',';
                    std::wstring cell = below(2) || fields[f]->find_first_of(L",\"\r\n") != std::wstring::npos ? quote(*fields[f]) : *fields[f];
                    if (bad && defect == 1) cell = *fields[f];                // Not quoted, needed or not.
                    if (bad && defect == 2) cell = quote(*fields[f]) + L"x";  // Text after the quote.
                    if (bad && defect == 3) cell = quote(*fields[f]).substr(0, fields[f]->size() / 2 + 1);  // Cut short.
                    // Cut right after a quote of its own, or bare and starting with one, it reads as a well-formed value.
                    if (bad && ((defect == 1 && fields[f]->starts_with(L'"')) || (defect == 3 && fields[f]->find(L'"') != std::wstring::npos))) {
                        looksQuoted = true;
                    }
                    if (bad && defect == 4) cell += L",more";
                    csv += cell;
                }
                if (defect == 5) csv += r == badRow ? L",SECRET" : L",";
                csv += lineBreak;
            }
        }
        std::string bytes;
        const size_t encoding = below(4);
        if (encoding < 2) {
            bytes = (encoding ? "\xEF\xBB\xBF" : "") + ToUtf8(csv);
        } else {
            bytes = "\xFF\xFE" + std::string(reinterpret_cast<const char*>(csv.data()), csv.size() * 2);
        }
        const bool damaged = !exported && below(6) == 0;
        if (damaged) bytes.insert(below(bytes.size() + 1), 1, "\xFF\x80\xC3\0"[below(4)]);

        CHECK(WriteFileFlushed(dir / L"in.csv", bytes));
        HeldFile file;
        CHECK(file.Open(dir / L"in.csv") && file.IsHeld());
        const auto content = file.Read(1 << 20);
        CHECK(content && *content == bytes);
        const auto decoded = DecodeStrict(*content);
        std::vector<Entry> imported;
        CsvReport report;
        if (!decoded || !ImportBrowserCsv(*decoded, imported, &report)) {
            CHECK(!exported);
            ++refused;
            continue;
        }
        if (!report.Exact()) {
            // Only a row without username, password and note leaves a good file in doubt.
            CHECK(!exported || (report.emptyRows && !report.doubtfulLine && report.columns.empty()));
            ++doubtful;
            continue;
        }
        ++exact;
        if (damaged || looksQuoted) continue;
        // Offered for deletion: everything written has to be in the vault file.
        std::vector<Entry> expected;
        for (Entry e : written) {
            if (e.name.empty()) e.name = e.url;
            if (!e.name.empty() || !e.username.empty() || !e.password.empty() || !e.notes.empty()) expected.push_back(e);
        }
        CHECK(ContainsAll(imported, expected) && ContainsAll(expected, imported));
        if (round % 40) continue;
        MergeEntries(vault.entries, imported, 1);
        CHECK(vault.Save());
        Vault saved;
        CHECK(saved.OpenWithKey(dir / L"vault.obex", vault.key()) == Vault::Result::Ok);
        CHECK(ContainsAll(saved.entries, expected));
    }
    CHECK(exact > 1000 && doubtful > 200 && refused > 200);
}

TEST(HeldFileDeletesOnlyWhatItRead) {
    const fs::path dir = ScratchDir();
    const fs::path path = dir / L"in.csv";
    const auto writable = [&path] {
        HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (file == INVALID_HANDLE_VALUE) return false;
        CloseHandle(file);
        return true;
    };
    CHECK(WriteFileFlushed(path, std::string_view("content")));
    {
        HeldFile file;
        CHECK(!file.Open(dir / L"missing.csv"));
        CHECK(file.Open(path) && file.IsHeld());
        CHECK(file.Delete() == HeldFile::Deleted::Failed);  // Not read yet.
        CHECK(!file.Read(6));
        CHECK(file.Read(7) == "content");
        // While it's held nobody can write, rename, replace or delete it.
        CHECK(!writable());
        CHECK(!DeleteFileW(path.c_str()));
        CHECK(!MoveFileW(path.c_str(), (dir / L"other.csv").c_str()));
        CHECK(file.Delete() == HeldFile::Deleted::Yes);
        CHECK(!fs::exists(path));
    }
    // Deleting one of its two names would leave the data in the other.
    const fs::path other = dir / L"other.csv";
    CHECK(WriteFileFlushed(path, std::string_view("content")));
    {
        HeldFile file;
        CHECK(file.Open(path) && file.Read(7) && !file.HasOtherNames());
        CHECK(CreateHardLinkW(other.c_str(), path.c_str(), nullptr));  // Made while it's held.
        CHECK(file.HasOtherNames());
        CHECK(file.Delete() == HeldFile::Deleted::OtherNames);
    }
    CHECK(fs::exists(path) && fs::exists(other));
    CHECK(DeleteFileW(other.c_str()));
    {
        HeldFile file;
        CHECK(file.Open(path) && file.Read(7) && file.Delete() == HeldFile::Deleted::Yes);
    }
    // Another app is writing to it: it can be read, never deleted.
    CHECK(WriteFileFlushed(path, std::string_view("content")));
    HANDLE writer = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(writer != INVALID_HANDLE_VALUE);
    {
        HeldFile file;
        const bool read = file.Open(path) && file.Read(100) == "content";
        const bool held = file.IsHeld();
        const auto deleted = file.Delete();
        CloseHandle(writer);
        CHECK(read && !held && deleted == HeldFile::Deleted::Failed);
        CHECK(fs::exists(path));
    }
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY);
    {
        HeldFile file;
        CHECK(file.Open(path) && file.Read(100));
        CHECK(file.Delete() == HeldFile::Deleted::Failed);
    }
    CHECK(fs::exists(path) && !writable());
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
    CHECK(writable());  // Closed again.
}

TEST(NoticesSurviveARestart) {
    const wchar_t* key = L"Software\\Obex Password Vault Tests";
    RegDeleteTreeW(HKEY_CURRENT_USER, key);
    CHECK(LoadNotices(key) == Notices{});
    const Notices both{kNoticeCode | kNoticeLost, Bytes(32, 7), Bytes(32, 9)};
    CHECK(SaveNotices(both, key));
    CHECK(LoadNotices(key) == both);
    CHECK(Settings().Save(key));  // Saving the settings keeps them.
    CHECK(LoadNotices(key) == both);
    const Notices unmarked{kNoticeCode, {}, {}};
    CHECK(SaveNotices(unmarked, key));
    CHECK(LoadNotices(key) == unmarked);
    // A flag whose marks are missing or cut short keeps the flag only.
    const auto raw = [key](DWORD type, const Bytes& data) {
        RegSetKeyValueW(HKEY_CURRENT_USER, key, L"Notices", type, data.data(), static_cast<DWORD>(data.size()));
        return LoadNotices(key);
    };
    CHECK(raw(REG_DWORD, {1, 0, 0, 0}) == unmarked);
    CHECK(raw(REG_BINARY, {1, 0, 0, 0, 5, 5, 5}) == unmarked);
    CHECK(raw(REG_BINARY, {1}) == Notices{});
    CHECK(raw(REG_BINARY, Bytes(500, 1)) == Notices{});
    CHECK(SaveNotices({}, key));
    CHECK(LoadNotices(key) == Notices{});
    RegDeleteTreeW(HKEY_CURRENT_USER, key);
}

TEST(NoticesBelongToOneVault) {
    const fs::path dir = ScratchDir();
    const fs::path path = dir / L"vault.obex";
    CHECK(ReadVaultMarks(path).file.empty() && ReadVaultMarks(path).recovery.empty());
    CHECK(WriteFileFlushed(path, std::string_view("not a vault")));
    CHECK(ReadVaultMarks(path).file.empty());

    Vault vault;
    vault.Create(path, L"master password", NewRecoveryCode());
    CHECK(vault.Save());
    const VaultMarks shown = ReadVaultMarks(path);
    CHECK(shown.recovery.size() == 32 && shown.file.size() == 32);
    fs::copy_file(path, dir / L"backup.obex");

    // Saving or changing the master password doesn't activate a code.
    vault.entries.push_back({L"A", L"", L"", L"p", L"", 1, 1});
    CHECK(vault.Save() && vault.ChangeMaster(L"another password"));
    VaultMarks now = ReadVaultMarks(path);
    CHECK(MatchNotice(shown.recovery, now.recovery) == NoticeMatch::Same);
    CHECK(MatchNotice(shown.file, now.file) == NoticeMatch::Other);

    // The flag stayed on after confirming the code: it's no longer about this vault.
    CHECK(vault.ChangeRecoveryCode(NewRecoveryCode()));
    now = ReadVaultMarks(path);
    CHECK(MatchNotice(shown.recovery, now.recovery) == NoticeMatch::Other);
    // An older copy put back isn't the file that lost something either.
    CHECK(MatchNotice(now.file, ReadVaultMarks(dir / L"backup.obex").file) == NoticeMatch::Other);

    Vault other;
    other.Create(dir / L"other.obex", L"master password", NewRecoveryCode());
    CHECK(other.Save());
    CHECK(MatchNotice(now.recovery, ReadVaultMarks(dir / L"other.obex").recovery) == NoticeMatch::Other);
    CHECK(MatchNotice({}, now.recovery) == NoticeMatch::Unknown);
    CHECK(MatchNotice(shown.recovery, {}) == NoticeMatch::Unknown);
}

TEST(GeneratorRules) {
    GeneratorOptions options;
    options.length = 4;
    for (int i = 0; i < 200; ++i) {
        const std::wstring password = GeneratePassword(options);
        CHECK(password.size() == 4);
        CHECK(password.find_first_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZ") != std::wstring::npos);
        CHECK(password.find_first_of(L"abcdefghijklmnopqrstuvwxyz") != std::wstring::npos);
        CHECK(password.find_first_of(L"0123456789") != std::wstring::npos);
    }
    options = {};
    options.length = 128;
    options.excludeAmbiguous = true;
    for (int i = 0; i < 50; ++i) CHECK(GeneratePassword(options).find_first_of(L"l1IO0") == std::wstring::npos);
    options.length = 500;
    CHECK(GeneratePassword(options).size() == 128);
    options = {};
    options.upper = options.lower = options.digits = options.symbols = false;
    CHECK(GeneratePassword(options).empty());
    CHECK(GeneratedEntropy(options) == 0);
}

TEST(StrengthEstimates) {
    CHECK(StrengthOf(EstimateEntropy(L"aaaaaaaaaa")) == Strength::VeryWeak);
    CHECK(StrengthOf(EstimateEntropy(L"1234567890")) == Strength::VeryWeak);
    CHECK(StrengthOf(EstimateEntropy(L"Tr0ub4dor&3xQ!zP9mV")) >= Strength::Strong);
    GeneratorOptions options;
    CHECK(StrengthOf(GeneratedEntropy(options)) == Strength::VeryStrong);
    CHECK(CrackTime(0) == L"Instantly");
    CHECK(CrackTime(200) == L"Billions of years or more");
}

TEST(HelloWrapRoundTrip) {
    Key vaultKey{};
    RandomBytes(vaultKey);
    const Bytes challenge = RandomBytes(32);
    const Bytes signature = RandomBytes(256);
    const HelloState state = MakeHelloState(challenge, signature, vaultKey);
    CHECK(state.IsUsable(7));
    auto unwrapped = UnwrapHelloKey(state, signature);
    CHECK(unwrapped && *unwrapped == vaultKey);
    Bytes other = signature;
    other[10] ^= 1;
    CHECK(!UnwrapHelloKey(state, other));

    HelloState old = state;
    old.masterTime -= 8 * 86400;
    CHECK(!old.IsUsable(7));
    CHECK(old.IsUsable(30));
    HelloState otherSession = state;
    otherSession.logonId ^= 1;
    CHECK(!otherSession.IsUsable(7));

    const fs::path path = ScratchDir() / L"hello.dat";
    CHECK(SaveHelloState(path, state));
    const auto loaded = LoadHelloState(path);
    CHECK(loaded && loaded->sealed == state.sealed && loaded->masterTime == state.masterTime);
}

TEST(SettingsRoundTrip) {
    const wchar_t* key = L"Software\\Obex Password Vault Tests";
    RegDeleteTreeW(HKEY_CURRENT_USER, key);
    Settings defaults = Settings::Load(key);
    CHECK(defaults.autoLockMinutes == 15 && defaults.masterEveryDays == 7 && defaults.hello);
    CHECK(defaults.openHotkey.key == 'O' && defaults.openHotkey.modifiers == (MOD_CONTROL | MOD_ALT));
    Settings changed;
    changed.autoLockMinutes = 0;
    changed.lockWithWindows = false;
    changed.hello = false;
    changed.masterEveryDays = 30;
    changed.generator.length = 64;
    changed.generator.symbols = false;
    changed.generator.excludeAmbiguous = true;
    changed.generatorCount = 12;
    CHECK(changed.Save(key));
    const Settings loaded = Settings::Load(key);
    CHECK(loaded.autoLockMinutes == 0 && !loaded.lockWithWindows && !loaded.hello && loaded.masterEveryDays == 30);
    CHECK(loaded.generator.length == 64 && !loaded.generator.symbols && loaded.generator.excludeAmbiguous && loaded.generatorCount == 12);
    RegDeleteTreeW(HKEY_CURRENT_USER, key);
}

int wmain() {
    int failed = 0;
    for (const auto& test : Tests()) {
        try {
            test.run();
            std::cout << "PASS " << test.name << "\n";
        } catch (const Failure& failure) {
            ++failed;
            std::cout << "FAIL " << test.name << ": " << failure.message << "\n";
        } catch (const std::exception& error) {
            ++failed;
            std::cout << "FAIL " << test.name << ": exception " << error.what() << "\n";
        }
    }
    std::error_code error;
    fs::remove_all(fs::temp_directory_path() / L"ObexTests", error);
    std::cout << Tests().size() - failed << " passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
