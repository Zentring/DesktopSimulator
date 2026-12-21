#include "ScreenshotStore.h"

#include <algorithm>
#include <format>
#include <fstream>

#include "AiSettings.h"

namespace {

constexpr wchar_t kFilePrefix[] = L"shot-";
constexpr wchar_t kFileSuffix[] = L".png";
constexpr wchar_t kFilePattern[] = L"shot-*.png";
constexpr std::size_t kMaxKeptScreenshots = 20;

// 檔名以時間命名，字典序就是時間序，找最舊的不必另外讀檔案時間
std::wstring NewFileName() {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    return std::format(L"{}{:04}{:02}{:02}-{:02}{:02}{:02}-{:03}{}", kFilePrefix, now.wYear, now.wMonth, now.wDay, now.wHour,
                       now.wMinute, now.wSecond, now.wMilliseconds, kFileSuffix);
}

std::vector<std::wstring> ListSavedNames(const std::wstring& folder) {
    std::vector<std::wstring> names;
    WIN32_FIND_DATAW found{};
    const HANDLE search = FindFirstFileW((folder + L"\\" + kFilePattern).c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) {
        return names;
    }
    do {
        names.push_back(found.cFileName);
    } while (FindNextFileW(search, &found));
    FindClose(search);
    std::sort(names.begin(), names.end());
    return names;
}

// 刪不掉（檔案被開著等）就留著，下一次截圖會再試；不影響這次截圖的結果
void RemoveOldest(const std::wstring& folder) {
    const std::vector<std::wstring> names = ListSavedNames(folder);
    for (std::size_t index = 0; index + kMaxKeptScreenshots < names.size(); ++index) {
        DeleteFileW((folder + L"\\" + names[index]).c_str());
    }
}

}  // namespace

HRESULT SaveScreenshot(const std::vector<char>& png, std::wstring& savedPath) {
    std::wstring folder;
    const HRESULT result = ai_settings::ResolveScreenshotFolder(folder, true);
    if (FAILED(result)) {
        return result;
    }
    savedPath = folder + L"\\" + NewFileName();
    {
        std::ofstream file(savedPath, std::ios::binary | std::ios::trunc);
        file.write(png.data(), static_cast<std::streamsize>(png.size()));
        if (!file.good()) {
            return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
        }
    }
    RemoveOldest(folder);
    return S_OK;
}
