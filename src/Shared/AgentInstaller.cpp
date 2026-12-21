#include "AgentInstaller.h"

// security.h 要求先宣告要用哪一組 SSPI 介面
#define SECURITY_WIN32
#include <security.h>
#include <taskschd.h>
#include <wrl/client.h>

#include <memory>
#include <string>

#include "AgentProtocol.h"

namespace agent_install {
namespace {

using Microsoft::WRL::ComPtr;

constexpr wchar_t kRootFolder[] = L"\\";
constexpr wchar_t kTaskDescription[] = L"Starts the Desktop Simulator session agent when a Child Session signs in";

struct BstrDeleter {
    void operator()(BSTR text) const { SysFreeString(text); }
};
using ScopedBstr = std::unique_ptr<OLECHAR[], BstrDeleter>;

ScopedBstr MakeBstr(const std::wstring& text) {
    return ScopedBstr(SysAllocStringLen(text.c_str(), static_cast<UINT>(text.size())));
}

VARIANT EmptyVariant() {
    VARIANT variant;
    VariantInit(&variant);
    return variant;
}

std::wstring EscapeXml(const std::wstring& text) {
    std::wstring escaped;
    for (const wchar_t character : text) {
        switch (character) {
            case L'&': escaped += L"&amp;"; break;
            case L'<': escaped += L"&lt;"; break;
            case L'>': escaped += L"&gt;"; break;
            case L'"': escaped += L"&quot;"; break;
            default: escaped += character; break;
        }
    }
    return escaped;
}

HRESULT CurrentUserName(std::wstring& name) {
    ULONG length = 0;
    GetUserNameExW(NameSamCompatible, nullptr, &length);
    if (length == 0) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    name.assign(length, L'\0');
    if (!GetUserNameExW(NameSamCompatible, name.data(), &length)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    name.resize(length);
    return S_OK;
}

// 工作以目前使用者的互動權杖執行：這樣程式才會出現在登入的那個工作階段，而不是背景的服務工作階段
std::wstring BuildTaskXml(const std::wstring& userName, const std::wstring& agentPath) {
    const std::wstring user = EscapeXml(userName);
    return std::wstring(L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>"
                        L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">"
                        L"<RegistrationInfo><Description>") + kTaskDescription + L"</Description></RegistrationInfo>"
           L"<Triggers><LogonTrigger><Enabled>true</Enabled><UserId>" + user + L"</UserId></LogonTrigger></Triggers>"
           L"<Principals><Principal id=\"Author\"><UserId>" + user + L"</UserId>"
           L"<LogonType>InteractiveToken</LogonType><RunLevel>LeastPrivilege</RunLevel></Principal></Principals>"
           L"<Settings><MultipleInstancesPolicy>Parallel</MultipleInstancesPolicy>"
           L"<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>"
           L"<StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"
           L"<ExecutionTimeLimit>PT0S</ExecutionTimeLimit><Enabled>true</Enabled></Settings>"
           L"<Actions Context=\"Author\"><Exec><Command>" + EscapeXml(agentPath) + L"</Command></Exec></Actions></Task>";
}

HRESULT OpenRootFolder(ComPtr<ITaskFolder>& folder) {
    ComPtr<ITaskService> service;
    HRESULT result = CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&service));
    if (FAILED(result)) {
        return result;
    }
    result = service->Connect(EmptyVariant(), EmptyVariant(), EmptyVariant(), EmptyVariant());
    if (FAILED(result)) {
        return result;
    }
    const ScopedBstr root = MakeBstr(kRootFolder);
    return service->GetFolder(root.get(), &folder);
}

}  // namespace

HRESULT InstallLogonTask(const std::wstring& agentPath) {
    std::wstring userName;
    HRESULT result = CurrentUserName(userName);
    if (FAILED(result)) {
        return result;
    }
    ComPtr<ITaskFolder> folder;
    result = OpenRootFolder(folder);
    if (FAILED(result)) {
        return result;
    }

    const ScopedBstr taskName = MakeBstr(agent_protocol::kLogonTaskName);
    const ScopedBstr xml = MakeBstr(BuildTaskXml(userName, agentPath));
    VARIANT user = EmptyVariant();
    user.vt = VT_BSTR;
    user.bstrVal = SysAllocString(userName.c_str());
    ComPtr<IRegisteredTask> registered;
    result = folder->RegisterTask(taskName.get(), xml.get(), TASK_CREATE_OR_UPDATE, user, EmptyVariant(),
                                  TASK_LOGON_INTERACTIVE_TOKEN, EmptyVariant(), &registered);
    VariantClear(&user);
    return result;
}

HRESULT RemoveLogonTask() {
    ComPtr<ITaskFolder> folder;
    HRESULT result = OpenRootFolder(folder);
    if (FAILED(result)) {
        return result;
    }
    const ScopedBstr taskName = MakeBstr(agent_protocol::kLogonTaskName);
    result = folder->DeleteTask(taskName.get(), 0);
    return result == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) ? S_OK : result;
}

HRESULT IsLogonTaskInstalled(bool& installed) {
    ComPtr<ITaskFolder> folder;
    HRESULT result = OpenRootFolder(folder);
    if (FAILED(result)) {
        return result;
    }
    const ScopedBstr taskName = MakeBstr(agent_protocol::kLogonTaskName);
    ComPtr<IRegisteredTask> task;
    result = folder->GetTask(taskName.get(), &task);
    if (result == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) {
        installed = false;
        return S_OK;
    }
    installed = SUCCEEDED(result);
    return result;
}

}  // namespace agent_install
