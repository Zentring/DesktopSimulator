#include "AiSettings.h"

#include "DataFolder.h"

namespace ai_settings {
namespace {

constexpr wchar_t kSettingsFileName[] = L"settings.ini";
constexpr wchar_t kAiSection[] = L"ai";
constexpr wchar_t kScreenshotKey[] = L"screenshot";
constexpr wchar_t kOverlayKey[] = L"overlay";
constexpr wchar_t kOverlayOff[] = L"off";
constexpr wchar_t kOverlayOn[] = L"on";
constexpr wchar_t kDeliveryInline[] = L"inline";
constexpr wchar_t kDeliveryFile[] = L"file";
constexpr wchar_t kScreenshotFolderName[] = L"screenshots";
constexpr wchar_t kSimulatorSection[] = L"simulator";
constexpr wchar_t kSimulatorPathKey[] = L"path";
constexpr DWORD kPathBufferChars = 4096;
constexpr DWORD kValueBufferChars = 16;

HRESULT ResolveSettingsPath(std::wstring& path, bool createFolder) {
    std::wstring folder;
    const HRESULT result = app_data::ResolveDataFolder(folder, createFolder);
    if (SUCCEEDED(result)) {
        path = folder + L"\\" + kSettingsFileName;
    }
    return result;
}

}  // namespace

ScreenshotDelivery ReadScreenshotDelivery() {
    std::wstring path;
    if (FAILED(ResolveSettingsPath(path, false))) {
        return ScreenshotDelivery::Inline;
    }
    wchar_t value[kValueBufferChars]{};
    GetPrivateProfileStringW(kAiSection, kScreenshotKey, kDeliveryInline, value, kValueBufferChars, path.c_str());
    return std::wstring(value) == kDeliveryFile ? ScreenshotDelivery::File : ScreenshotDelivery::Inline;
}

HRESULT WriteScreenshotDelivery(ScreenshotDelivery delivery) {
    std::wstring path;
    const HRESULT result = ResolveSettingsPath(path, true);
    if (FAILED(result)) {
        return result;
    }
    const wchar_t* value = delivery == ScreenshotDelivery::File ? kDeliveryFile : kDeliveryInline;
    return WritePrivateProfileStringW(kAiSection, kScreenshotKey, value, path.c_str()) ? S_OK
                                                                                      : HRESULT_FROM_WIN32(GetLastError());
}

bool ReadActivityOverlayEnabled() {
    std::wstring path;
    if (FAILED(ResolveSettingsPath(path, false))) {
        return true;
    }
    wchar_t value[kValueBufferChars]{};
    GetPrivateProfileStringW(kAiSection, kOverlayKey, kOverlayOn, value, kValueBufferChars, path.c_str());
    return std::wstring(value) != kOverlayOff;
}

HRESULT WriteActivityOverlayEnabled(bool enabled) {
    std::wstring path;
    const HRESULT result = ResolveSettingsPath(path, true);
    if (FAILED(result)) {
        return result;
    }
    return WritePrivateProfileStringW(kAiSection, kOverlayKey, enabled ? kOverlayOn : kOverlayOff, path.c_str())
               ? S_OK
               : HRESULT_FROM_WIN32(GetLastError());
}

std::wstring ReadSimulatorPath() {
    std::wstring settingsPath;
    if (FAILED(ResolveSettingsPath(settingsPath, false))) {
        return {};
    }
    std::wstring value(kPathBufferChars, L'\0');
    const DWORD length = GetPrivateProfileStringW(kSimulatorSection, kSimulatorPathKey, L"", value.data(), kPathBufferChars, settingsPath.c_str());
    // 緩衝區剛好填滿代表被截斷，截斷的路徑不能拿來啟動程式
    if (length == 0 || length >= kPathBufferChars - 1) {
        return {};
    }
    value.resize(length);
    return value;
}

HRESULT WriteSimulatorPath(const std::wstring& path) {
    if (ReadSimulatorPath() == path) {
        return S_OK;
    }
    std::wstring settingsPath;
    const HRESULT result = ResolveSettingsPath(settingsPath, true);
    if (FAILED(result)) {
        return result;
    }
    return WritePrivateProfileStringW(kSimulatorSection, kSimulatorPathKey, path.c_str(), settingsPath.c_str()) ? S_OK
                                                                                                                : HRESULT_FROM_WIN32(GetLastError());
}

void ClearSimulatorPath() {
    std::wstring settingsPath;
    if (SUCCEEDED(ResolveSettingsPath(settingsPath, false))) {
        // 值給 nullptr 是刪除該鍵；檔案本來就沒有也無妨
        WritePrivateProfileStringW(kSimulatorSection, kSimulatorPathKey, nullptr, settingsPath.c_str());
    }
}

HRESULT ResolveScreenshotFolder(std::wstring& folder, bool createIfMissing) {
    std::wstring dataFolder;
    HRESULT result = app_data::ResolveDataFolder(dataFolder, createIfMissing);
    if (FAILED(result)) {
        return result;
    }
    folder = dataFolder + L"\\" + kScreenshotFolderName;
    if (createIfMissing && !CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    return S_OK;
}

}  // namespace ai_settings
