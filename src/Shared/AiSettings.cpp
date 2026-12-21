#include "AiSettings.h"

#include "DataFolder.h"

namespace ai_settings {
namespace {

constexpr wchar_t kSettingsFileName[] = L"settings.ini";
constexpr wchar_t kAiSection[] = L"ai";
constexpr wchar_t kScreenshotKey[] = L"screenshot";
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
