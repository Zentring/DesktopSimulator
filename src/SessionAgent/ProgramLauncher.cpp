#include "ProgramLauncher.h"

#include <objbase.h>
#include <shellapi.h>

#include <thread>

#include "ErrorText.h"

namespace agent {
namespace {

constexpr wchar_t kPathSeparators[] = L"\\/";

// 檔案存在時，工作目錄預設為它所在的資料夾：被除錯的程式常用相對路徑讀自己旁邊的設定與資源
std::wstring DefaultDirectoryFor(const std::wstring& file) {
    const DWORD attributes = GetFileAttributesW(file.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        return {};
    }
    const std::size_t separator = file.find_last_of(kPathSeparators);
    return separator == std::wstring::npos ? std::wstring{} : file.substr(0, separator);
}

HRESULT ExecuteOnApartmentThread(const LaunchRequest& request, DWORD& processId, HANDLE& processHandle) {
    const std::wstring directory = request.directory.empty() ? DefaultDirectoryFor(request.file) : request.directory;
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    // NO_UI：找不到檔案時不要跳錯誤對話框（Child Session 裡沒人會按），改回傳錯誤；
    // NOASYNC：等外殼處理完再回來，才拿得到行程控制代碼
    info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC;
    info.lpFile = request.file.c_str();
    info.lpParameters = request.arguments.empty() ? nullptr : request.arguments.c_str();
    info.lpDirectory = directory.empty() ? nullptr : directory.c_str();
    info.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&info)) {
        return simulator::Traced(simulator::LastErrorAsHResult(), L"ShellExecuteEx");
    }
    if (info.hProcess != nullptr) {
        processId = GetProcessId(info.hProcess);
        processHandle = info.hProcess;
    }
    return S_OK;
}

}  // namespace

HRESULT LaunchProgram(const LaunchRequest& request, DWORD& processId, HANDLE& processHandle) {
    processId = 0;
    processHandle = nullptr;
    HRESULT result = E_FAIL;
    // 外殼的處理常式要單執行緒公寓；代理程式的主執行緒是多執行緒公寓，所以另開一條執行緒來做
    std::thread worker([&] {
        const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        if (FAILED(initialized)) {
            result = simulator::Traced(initialized, L"CoInitializeEx(launch)");
            return;
        }
        result = ExecuteOnApartmentThread(request, processId, processHandle);
        CoUninitialize();
    });
    worker.join();
    return result;
}

}  // namespace agent
