#include "AiSettings.h"

#include "DataFolder.h"

namespace ai_settings {
namespace {

constexpr wchar_t kSettingsFileName[] = L"settings.ini";
constexpr wchar_t kAiSection[] = L"ai";
constexpr wchar_t kScreenshotKey[] = L"screenshot";
constexpr wchar_t kOverlayKey[] = L"overlay";
constexpr wchar_t kSessionSection[] = L"session";
constexpr wchar_t kShutdownKey[] = L"shutdown";
constexpr wchar_t kStartupAppsKey[] = L"startup";
constexpr wchar_t kDisplaySection[] = L"display";
constexpr wchar_t kCustomKey[] = L"custom";
constexpr DWORD kCustomBufferChars = 64;
constexpr wchar_t kValueBlocked[] = L"blocked";
constexpr wchar_t kValueAllowed[] = L"allowed";
constexpr wchar_t kOverlayOff[] = L"off";
constexpr wchar_t kOverlayOn[] = L"on";
constexpr wchar_t kDeliveryInline[] = L"inline";
constexpr wchar_t kDeliveryFile[] = L"file";
constexpr wchar_t kScreenshotFolderName[] = L"screenshots";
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

bool ReadSessionShutdownBlocked() {
    std::wstring path;
    if (FAILED(ResolveSettingsPath(path, false))) {
        return true;
    }
    wchar_t value[kValueBufferChars]{};
    GetPrivateProfileStringW(kSessionSection, kShutdownKey, kValueBlocked, value, kValueBufferChars, path.c_str());
    return std::wstring(value) != kValueAllowed;
}

HRESULT WriteSessionShutdownBlocked(bool blocked) {
    std::wstring path;
    const HRESULT result = ResolveSettingsPath(path, true);
    if (FAILED(result)) {
        return result;
    }
    return WritePrivateProfileStringW(kSessionSection, kShutdownKey, blocked ? kValueBlocked : kValueAllowed,
                                      path.c_str())
               ? S_OK
               : HRESULT_FROM_WIN32(GetLastError());
}

bool ReadStartupAppsBlocked() {
    std::wstring path;
    if (FAILED(ResolveSettingsPath(path, false))) {
        return true;
    }
    wchar_t value[kValueBufferChars]{};
    GetPrivateProfileStringW(kSessionSection, kStartupAppsKey, kValueBlocked, value, kValueBufferChars, path.c_str());
    return std::wstring(value) != kValueAllowed;
}

HRESULT WriteStartupAppsBlocked(bool blocked) {
    std::wstring path;
    const HRESULT result = ResolveSettingsPath(path, true);
    if (FAILED(result)) {
        return result;
    }
    return WritePrivateProfileStringW(kSessionSection, kStartupAppsKey, blocked ? kValueBlocked : kValueAllowed,
                                      path.c_str())
               ? S_OK
               : HRESULT_FROM_WIN32(GetLastError());
}

std::wstring ReadCustomResolution() {
    std::wstring path;
    if (FAILED(ResolveSettingsPath(path, false))) {
        return {};
    }
    wchar_t value[kCustomBufferChars]{};
    GetPrivateProfileStringW(kDisplaySection, kCustomKey, L"", value, kCustomBufferChars, path.c_str());
    return value;
}

HRESULT WriteCustomResolution(const std::wstring& value) {
    std::wstring path;
    const HRESULT result = ResolveSettingsPath(path, true);
    if (FAILED(result)) {
        return result;
    }
    return WritePrivateProfileStringW(kDisplaySection, kCustomKey, value.c_str(), path.c_str())
               ? S_OK
               : HRESULT_FROM_WIN32(GetLastError());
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
