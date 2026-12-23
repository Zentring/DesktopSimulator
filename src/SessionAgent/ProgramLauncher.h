#pragma once

#include <windows.h>

#include <string>

namespace agent {

struct LaunchRequest {
    std::wstring file;
    std::wstring arguments;
    std::wstring directory;  // 空的就用 file 所在資料夾（檔案存在時），行為與在檔案總管按兩下相同
};

// 在代理程式所在的工作階段啟動程式或開啟檔案（等同在檔案總管按兩下：.exe、文件、ms-settings: 之類都行）。
// 不等程式結束。processId 是新程序的編號，系統沒有回報（例如交給既有程序處理的文件）時是 0。
// processHandle 是該程序的控制代碼，所有權交給呼叫端；系統沒有回報時是 nullptr。
// 找不到檔案時回傳 ERROR_FILE_NOT_FOUND 或 ERROR_PATH_NOT_FOUND 對應的 HRESULT
HRESULT LaunchProgram(const LaunchRequest& request, DWORD& processId, HANDLE& processHandle);

}  // namespace agent
