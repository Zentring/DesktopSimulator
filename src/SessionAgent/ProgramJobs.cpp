#include "ProgramJobs.h"

#include <algorithm>
#include <memory>
#include <mutex>

#include "ErrorText.h"

namespace agent {
namespace {

// 追蹤的程式上限；超過時丟掉最舊的已結束項目，避免長時間運作後無限增長
constexpr std::size_t kMaxTrackedPrograms = 64;
// 一個工作裡同時查詢的行程數上限；編譯之類的工作也不會有這麼多行程
constexpr std::size_t kMaxProcessesPerJob = 256;
constexpr UINT kKilledExitCode = 1;

using NtSuspendProcessFunction = LONG(NTAPI*)(HANDLE);
using NtResumeProcessFunction = LONG(NTAPI*)(HANDLE);

struct HandleCloser {
    void operator()(HANDLE handle) const {
        if (handle != nullptr) {
            CloseHandle(handle);
        }
    }
};
using OwnedHandle = std::unique_ptr<void, HandleCloser>;

struct TrackedProgram {
    int id = 0;
    DWORD processId = 0;
    std::wstring file;
    OwnedHandle process;
    OwnedHandle job;  // 放不進 Job Object 時是空的，結束時退而只結束主行程
    ULONGLONG startTick = 0;
};

std::mutex g_lock;
std::vector<TrackedProgram> g_programs;
int g_nextId = 1;
bool g_frozen = false;

bool HasExited(const TrackedProgram& program, DWORD& exitCode) {
    return GetExitCodeProcess(program.process.get(), &exitCode) && exitCode != STILL_ACTIVE;
}

OwnedHandle CreateJobAndAssign(HANDLE process) {
    OwnedHandle job(CreateJobObjectW(nullptr, nullptr));
    if (!job) {
        simulator::TraceFailure(L"CreateJobObject", simulator::LastErrorAsHResult());
        return nullptr;
    }
    if (!AssignProcessToJobObject(job.get(), process)) {
        simulator::TraceFailure(L"AssignProcessToJobObject", simulator::LastErrorAsHResult());
        return nullptr;
    }
    return job;
}

// 工作裡目前的行程編號；沒有 Job Object 時只有主行程
std::vector<DWORD> ProcessIdsOf(const TrackedProgram& program) {
    if (!program.job) {
        return {program.processId};
    }
    constexpr std::size_t kBufferBytes = sizeof(JOBOBJECT_BASIC_PROCESS_ID_LIST) + kMaxProcessesPerJob * sizeof(ULONG_PTR);
    std::vector<char> buffer(kBufferBytes);
    auto* list = reinterpret_cast<JOBOBJECT_BASIC_PROCESS_ID_LIST*>(buffer.data());
    if (!QueryInformationJobObject(program.job.get(), JobObjectBasicProcessIdList, list, static_cast<DWORD>(buffer.size()), nullptr)) {
        simulator::TraceFailure(L"QueryInformationJobObject", simulator::LastErrorAsHResult());
        return {program.processId};
    }
    std::vector<DWORD> processIds;
    for (DWORD index = 0; index < list->NumberOfProcessIdsInList; ++index) {
        processIds.push_back(static_cast<DWORD>(list->ProcessIdList[index]));
    }
    return processIds;
}

// NtSuspendProcess 沒有公開的標頭，但自 Windows XP 起一直在 ntdll，工作管理員的「暫停」也用它
void ApplyToProcesses(const TrackedProgram& program, const char* functionName) {
    static const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    const auto action = reinterpret_cast<NtSuspendProcessFunction>(GetProcAddress(ntdll, functionName));
    if (action == nullptr) {
        simulator::TraceFailure(L"GetProcAddress(NtSuspendProcess)", simulator::LastErrorAsHResult());
        return;
    }
    for (const DWORD processId : ProcessIdsOf(program)) {
        const OwnedHandle target(OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, processId));
        if (target) {
            action(target.get());
        }
    }
}

void DropOldestExitedProgramIfFull() {
    if (g_programs.size() < kMaxTrackedPrograms) {
        return;
    }
    const auto oldest = std::find_if(g_programs.begin(), g_programs.end(), [](const TrackedProgram& program) {
        DWORD exitCode = 0;
        return HasExited(program, exitCode);
    });
    if (oldest != g_programs.end()) {
        g_programs.erase(oldest);
    }
}

void EndTracked(const TrackedProgram& program) {
    if (program.job) {
        TerminateJobObject(program.job.get(), kKilledExitCode);
    } else {
        TerminateProcess(program.process.get(), kKilledExitCode);
    }
}

}  // namespace

int TrackProgram(HANDLE process, const std::wstring& file) {
    if (process == nullptr) {
        return 0;
    }
    const std::lock_guard<std::mutex> guard(g_lock);
    DropOldestExitedProgramIfFull();
    TrackedProgram program;
    program.id = g_nextId++;
    program.processId = GetProcessId(process);
    program.file = file;
    program.process.reset(process);
    program.job = CreateJobAndAssign(process);
    program.startTick = GetTickCount64();
    const int id = program.id;
    g_programs.push_back(std::move(program));
    return id;
}

std::vector<ProgramInfo> ListPrograms() {
    const std::lock_guard<std::mutex> guard(g_lock);
    std::vector<ProgramInfo> programs;
    for (const TrackedProgram& tracked : g_programs) {
        ProgramInfo info;
        info.id = tracked.id;
        info.processId = tracked.processId;
        info.file = tracked.file;
        info.elapsedMilliseconds = GetTickCount64() - tracked.startTick;
        info.state = HasExited(tracked, info.exitCode) ? ProgramState::Exited : (g_frozen ? ProgramState::Suspended : ProgramState::Running);
        programs.push_back(std::move(info));
    }
    return programs;
}

HRESULT EndProgram(int id) {
    const std::lock_guard<std::mutex> guard(g_lock);
    const auto found = std::find_if(g_programs.begin(), g_programs.end(), [id](const TrackedProgram& program) { return program.id == id; });
    if (found == g_programs.end()) {
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    }
    // 凍結中的行程收不到結束的訊號之前要先解凍，否則會一直卡在待結束的狀態
    if (g_frozen) {
        ApplyToProcesses(*found, "NtResumeProcess");
    }
    EndTracked(*found);
    return S_OK;
}

void EndAllPrograms() {
    const std::lock_guard<std::mutex> guard(g_lock);
    for (const TrackedProgram& program : g_programs) {
        if (g_frozen) {
            ApplyToProcesses(program, "NtResumeProcess");
        }
        EndTracked(program);
    }
    g_frozen = false;
}

void FreezePrograms() {
    const std::lock_guard<std::mutex> guard(g_lock);
    if (g_frozen) {
        return;
    }
    g_frozen = true;
    for (const TrackedProgram& program : g_programs) {
        DWORD exitCode = 0;
        if (!HasExited(program, exitCode)) {
            ApplyToProcesses(program, "NtSuspendProcess");
        }
    }
}

void ThawPrograms() {
    const std::lock_guard<std::mutex> guard(g_lock);
    if (!g_frozen) {
        return;
    }
    g_frozen = false;
    for (const TrackedProgram& program : g_programs) {
        DWORD exitCode = 0;
        if (!HasExited(program, exitCode)) {
            ApplyToProcesses(program, "NtResumeProcess");
        }
    }
}

}  // namespace agent
