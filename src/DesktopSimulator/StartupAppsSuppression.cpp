#include "StartupAppsSuppression.h"

#include <shlobj.h>

#include <format>
#include <set>
#include <string>
#include <vector>

#include "AppConstants.h"
#include "DataFolder.h"
#include "ErrorText.h"

namespace simulator {
namespace {

constexpr wchar_t kJournalFileName[] = L"startup-journal.ini";
constexpr wchar_t kMetaSection[] = L"meta";
constexpr wchar_t kCountKey[] = L"count";
constexpr wchar_t kOwnerKey[] = L"owner";
constexpr wchar_t kGroupKey[] = L"group";
constexpr wchar_t kNameKey[] = L"name";
constexpr wchar_t kPresentKey[] = L"present";
constexpr wchar_t kTypeKey[] = L"type";
constexpr wchar_t kDataKey[] = L"data";
constexpr DWORD kHexDigitsPerByte = 2;
constexpr DWORD kRegistryValueNameCapacity = 16384;  // 登錄值名稱的長度上限
constexpr wchar_t kStartupFolderPattern[] = L"\\*";
constexpr wchar_t kDesktopIniName[] = L"desktop.ini";

// 前三個對應 StartupApproved 底下的子機碼；RunOnce 沒有停用旗標，改成連線期間把值移走。
// 數字也是備份檔裡存的編號，改動順序會讓舊備份還原到錯的地方
enum class Group : int { Run = 0, Run32 = 1, StartupFolder = 2, RunOnce = 3 };

// 這個群組的項目被我們改動的機碼：停用旗標所在處，或 RunOnce 值本身所在處
const wchar_t* StateSubKey(Group group) {
    switch (group) {
        case Group::Run:
            return kStartupApprovedRunKey;
        case Group::Run32:
            return kStartupApprovedRun32Key;
        case Group::StartupFolder:
            return kStartupApprovedFolderKey;
        case Group::RunOnce:
            return kRunOnceKey;
    }
    return kStartupApprovedRunKey;
}

// 工作管理員寫的格式：第一個位元組奇數代表停用（0x02、0x06 為啟用，0x03、0x07 為停用），後面是停用時間
constexpr BYTE kDisabledApproval[kStartupApprovalValueBytes] = {0x03};

// 登錄值的原始內容；不展開環境變數，還原時才不會寫進別人的路徑
struct SavedValue {
    bool present = false;
    DWORD type = REG_NONE;
    std::vector<BYTE> data;
};

struct StartupEntry {
    Group group = Group::Run;
    std::wstring name;
    SavedValue original;
};

bool operator<(const StartupEntry& left, const StartupEntry& right) {
    return left.group != right.group ? left.group < right.group : left.name < right.name;
}

HRESULT ReadRawValue(const wchar_t* subKey, const std::wstring& name, SavedValue& saved) {
    DWORD size = 0;
    DWORD type = REG_NONE;
    LSTATUS status = RegGetValueW(HKEY_CURRENT_USER, subKey, name.c_str(), RRF_RT_ANY | RRF_NOEXPAND, &type, nullptr, &size);
    if (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND) {
        saved = SavedValue{};
        return S_OK;
    }
    if (status != ERROR_SUCCESS) {
        return HRESULT_FROM_WIN32(status);
    }
    saved.data.assign(size, 0);
    status = RegGetValueW(HKEY_CURRENT_USER, subKey, name.c_str(), RRF_RT_ANY | RRF_NOEXPAND, &type, saved.data.data(), &size);
    if (status != ERROR_SUCCESS) {
        return HRESULT_FROM_WIN32(status);
    }
    saved.data.resize(size);
    saved.present = true;
    saved.type = type;
    return S_OK;
}

HRESULT WriteRawValue(const wchar_t* subKey, const std::wstring& name, DWORD type, const BYTE* data, DWORD size) {
    HKEY key = nullptr;
    LSTATUS status = RegCreateKeyExW(HKEY_CURRENT_USER, subKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr);
    if (status != ERROR_SUCCESS) {
        return HRESULT_FROM_WIN32(status);
    }
    status = RegSetValueExW(key, name.c_str(), 0, type, data, size);
    RegCloseKey(key);
    return HRESULT_FROM_WIN32(status);
}

HRESULT DeleteValue(const wchar_t* subKey, const std::wstring& name) {
    HKEY key = nullptr;
    LSTATUS status = RegOpenKeyExW(HKEY_CURRENT_USER, subKey, 0, KEY_SET_VALUE, &key);
    if (status == ERROR_FILE_NOT_FOUND) {
        return S_OK;
    }
    if (status != ERROR_SUCCESS) {
        return HRESULT_FROM_WIN32(status);
    }
    status = RegDeleteValueW(key, name.c_str());
    RegCloseKey(key);
    return (status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND) ? S_OK : HRESULT_FROM_WIN32(status);
}

HRESULT RestoreEntry(const StartupEntry& entry) {
    const wchar_t* subKey = StateSubKey(entry.group);
    if (!entry.original.present) {
        return DeleteValue(subKey, entry.name);
    }
    return WriteRawValue(subKey, entry.name, entry.original.type, entry.original.data.data(),
                         static_cast<DWORD>(entry.original.data.size()));
}

// ---- 收集目前的啟動項目 ----

void AddRunValueNames(HKEY root, const wchar_t* subKey, Group group, std::set<StartupEntry>& entries) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) {
        return;  // 沒有這個機碼就是沒有項目，不是錯誤
    }
    std::wstring name(kRegistryValueNameCapacity, L'\0');
    for (DWORD index = 0;; ++index) {
        DWORD length = kRegistryValueNameCapacity;
        const LSTATUS status = RegEnumValueW(key, index, name.data(), &length, nullptr, nullptr, nullptr, nullptr);
        if (status != ERROR_SUCCESS) {
            break;
        }
        StartupEntry entry;
        entry.group = group;
        entry.name.assign(name.data(), length);
        entries.insert(std::move(entry));
    }
    RegCloseKey(key);
}

void AddStartupFolderFiles(const KNOWNFOLDERID& folderId, std::set<StartupEntry>& entries) {
    PWSTR rawFolder = nullptr;
    if (FAILED(SHGetKnownFolderPath(folderId, 0, nullptr, &rawFolder))) {
        CoTaskMemFree(rawFolder);
        return;
    }
    const std::wstring pattern = std::wstring(rawFolder) + kStartupFolderPattern;
    CoTaskMemFree(rawFolder);

    WIN32_FIND_DATAW found{};
    const HANDLE search = FindFirstFileW(pattern.c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 && _wcsicmp(found.cFileName, kDesktopIniName) != 0) {
            StartupEntry entry;
            entry.group = Group::StartupFolder;
            entry.name = found.cFileName;
            entries.insert(std::move(entry));
        }
    } while (FindNextFileW(search, &found));
    FindClose(search);
}

std::vector<StartupEntry> CollectStartupEntries() {
    std::set<StartupEntry> entries;  // 同名的 HKCU 與 HKLM 項目共用同一個停用旗標，去重
    AddRunValueNames(HKEY_CURRENT_USER, kRunKey, Group::Run, entries);
    AddRunValueNames(HKEY_CURRENT_USER, kRunOnceKey, Group::RunOnce, entries);
    AddRunValueNames(HKEY_LOCAL_MACHINE, kRunKey, Group::Run, entries);
    AddRunValueNames(HKEY_LOCAL_MACHINE, kRunKeyWow64, Group::Run32, entries);
    AddStartupFolderFiles(FOLDERID_Startup, entries);
    AddStartupFolderFiles(FOLDERID_CommonStartup, entries);
    return {entries.begin(), entries.end()};
}

// ---- 備份檔 ----

std::wstring EncodeHex(const BYTE* bytes, size_t count) {
    std::wstring text;
    text.reserve(count * kHexDigitsPerByte);
    for (size_t index = 0; index < count; ++index) {
        text += std::format(L"{:02x}", bytes[index]);
    }
    return text;
}

std::vector<BYTE> DecodeHex(const std::wstring& text) {
    std::vector<BYTE> bytes;
    for (size_t index = 0; index + 1 < text.size(); index += kHexDigitsPerByte) {
        bytes.push_back(static_cast<BYTE>(std::stoul(text.substr(index, kHexDigitsPerByte), nullptr, 16)));
    }
    return bytes;
}

// 名稱可能有任何字元，轉成十六進位才不會被 ini 的格式吃掉
std::wstring EncodeName(const std::wstring& name) {
    return EncodeHex(reinterpret_cast<const BYTE*>(name.data()), name.size() * sizeof(wchar_t));
}

std::wstring DecodeName(const std::wstring& hex) {
    const std::vector<BYTE> bytes = DecodeHex(hex);
    return std::wstring(reinterpret_cast<const wchar_t*>(bytes.data()), bytes.size() / sizeof(wchar_t));
}

HRESULT ResolveJournalPath(std::wstring& path) {
    std::wstring folder;
    const HRESULT result = app_data::ResolveDataFolder(folder, true);
    if (SUCCEEDED(result)) {
        path = folder + L"\\" + kJournalFileName;
    }
    return result;
}

std::wstring EntrySection(size_t index) {
    return std::format(L"entry{}", index);
}

bool WriteJournalValue(const std::wstring& path, const std::wstring& section, const wchar_t* key, const std::wstring& value) {
    return WritePrivateProfileStringW(section.c_str(), key, value.c_str(), path.c_str()) != FALSE;
}

// 超過備份檔單一值上限的項目讀回來會被截斷，還原就會寫壞，所以不動它
bool FitsInJournal(const StartupEntry& entry) {
    const size_t nameChars = entry.name.size() * sizeof(wchar_t) * kHexDigitsPerByte;
    const size_t dataChars = entry.original.data.size() * kHexDigitsPerByte;
    return nameChars <= kJournalHexBufferChars && dataChars <= kJournalHexBufferChars;
}

HRESULT WriteJournal(const std::wstring& path, const std::vector<StartupEntry>& entries) {
    for (size_t index = 0; index < entries.size(); ++index) {
        const StartupEntry& entry = entries[index];
        const std::wstring section = EntrySection(index);
        const bool written =
            WriteJournalValue(path, section, kGroupKey, std::to_wstring(static_cast<int>(entry.group))) &&
            WriteJournalValue(path, section, kNameKey, EncodeName(entry.name)) &&
            WriteJournalValue(path, section, kPresentKey, entry.original.present ? L"1" : L"0") &&
            WriteJournalValue(path, section, kTypeKey, std::to_wstring(entry.original.type)) &&
            WriteJournalValue(path, section, kDataKey, EncodeHex(entry.original.data.data(), entry.original.data.size()));
        if (!written) {
            return LastErrorAsHResult();
        }
    }
    if (!WriteJournalValue(path, kMetaSection, kOwnerKey, std::to_wstring(GetCurrentProcessId()))) {
        return LastErrorAsHResult();
    }
    // 筆數最後才寫：備份寫到一半當機時，沒有筆數代表不完整，還原時什麼都不動（那時也還沒改任何設定）
    return WriteJournalValue(path, kMetaSection, kCountKey, std::to_wstring(entries.size())) ? S_OK : LastErrorAsHResult();
}

StartupEntry ReadJournalEntry(const std::wstring& path, size_t index) {
    const std::wstring section = EntrySection(index);
    StartupEntry entry;
    entry.group = static_cast<Group>(GetPrivateProfileIntW(section.c_str(), kGroupKey, 0, path.c_str()));
    entry.original.present = GetPrivateProfileIntW(section.c_str(), kPresentKey, 0, path.c_str()) != 0;
    entry.original.type = GetPrivateProfileIntW(section.c_str(), kTypeKey, REG_NONE, path.c_str());

    std::wstring buffer(kJournalHexBufferChars, L'\0');
    DWORD length = GetPrivateProfileStringW(section.c_str(), kNameKey, L"", buffer.data(), static_cast<DWORD>(buffer.size()), path.c_str());
    entry.name = DecodeName(std::wstring(buffer.data(), length));
    length = GetPrivateProfileStringW(section.c_str(), kDataKey, L"", buffer.data(), static_cast<DWORD>(buffer.size()), path.c_str());
    entry.original.data = DecodeHex(std::wstring(buffer.data(), length));
    return entry;
}

HRESULT DisableEntry(const StartupEntry& entry) {
    if (entry.group == Group::RunOnce) {
        return DeleteValue(kRunOnceKey, entry.name);
    }
    return WriteRawValue(StateSubKey(entry.group), entry.name, REG_BINARY, kDisabledApproval, sizeof(kDisabledApproval));
}

// requiredOwner 為 kAnyOwner 時不看是誰留下的備份；否則只在備份是該行程留下的才還原，
// 免得看守行程晚醒來，把新一輪連線剛套用的設定還原掉
constexpr DWORD kAnyOwner = 0;

void RestoreFromJournal(DWORD requiredOwner) {
    std::wstring journalPath;
    if (FAILED(ResolveJournalPath(journalPath)) || GetFileAttributesW(journalPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        return;
    }
    if (requiredOwner != kAnyOwner &&
        GetPrivateProfileIntW(kMetaSection, kOwnerKey, 0, journalPath.c_str()) != requiredOwner) {
        return;
    }

    const UINT count = GetPrivateProfileIntW(kMetaSection, kCountKey, 0, journalPath.c_str());
    bool allRestored = true;
    for (UINT index = 0; index < count; ++index) {
        const HRESULT result = RestoreEntry(ReadJournalEntry(journalPath, index));
        if (FAILED(result)) {
            TraceFailure(L"RestoreStartupEntry", result);
            allRestored = false;
        }
    }
    // 沒還原完就留著備份，下次再試，不然原值就永遠找不回來了
    if (allRestored && !DeleteFileW(journalPath.c_str())) {
        TraceFailure(L"DeleteFile(startup journal)", LastErrorAsHResult());
    }
}

}  // namespace

HRESULT BeginStartupAppsSuppression() {
    // 上次沒還原完的先還原，否則備份裡存的會是被我們改過的值
    EndStartupAppsSuppression();

    std::vector<StartupEntry> entries = CollectStartupEntries();
    if (entries.empty()) {
        return S_OK;  // 沒有啟動項目，沒有東西要擋，也不必動任何設定
    }

    std::wstring journalPath;
    HRESULT result = ResolveJournalPath(journalPath);
    for (StartupEntry& entry : entries) {
        if (FAILED(result)) {
            break;
        }
        result = ReadRawValue(StateSubKey(entry.group), entry.name, entry.original);
    }
    std::erase_if(entries, [](const StartupEntry& entry) { return !FitsInJournal(entry); });
    if (SUCCEEDED(result)) {
        result = WriteJournal(journalPath, entries);
    }
    for (const StartupEntry& entry : entries) {
        if (FAILED(result)) {
            break;
        }
        result = DisableEntry(entry);
    }
    if (FAILED(result)) {
        TraceFailure(L"BeginStartupAppsSuppression", result);
        EndStartupAppsSuppression();
    }
    return result;
}

void EndStartupAppsSuppression() {
    RestoreFromJournal(kAnyOwner);
}

void EndStartupAppsSuppressionOwnedBy(DWORD ownerProcessId) {
    RestoreFromJournal(ownerProcessId);
}

}  // namespace simulator
