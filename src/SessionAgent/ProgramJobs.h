#pragma once

#include <windows.h>

#include <string>
#include <vector>

namespace agent {

enum class ProgramState {
    Running,
    Suspended,  // 使用者按了「暫停 AI」，程式被凍結
    Exited,
};

struct ProgramInfo {
    int id = 0;
    DWORD processId = 0;
    std::wstring file;
    ProgramState state = ProgramState::Running;
    DWORD exitCode = 0;  // 只有 Exited 有意義
    ULONGLONG elapsedMilliseconds = 0;
};

// 記下 AI 啟動的程式，讓使用者的「暫停」與「結束」有東西可以管。每個程式放進自己的 Job Object：
// 它之後開的子行程跟著算，凍結與結束才不會漏掉。process 的所有權交給這裡（可能是 nullptr，
// 表示系統把檔案交給既有的程序處理，沒有東西可追蹤，回傳 0）。回傳工作編號
int TrackProgram(HANDLE process, const std::wstring& file);

std::vector<ProgramInfo> ListPrograms();

// 結束一個程式與它的子行程。沒有這個編號時回傳 ERROR_NOT_FOUND 對應的 HRESULT
HRESULT EndProgram(int id);
void EndAllPrograms();

// 凍結或解凍所有追蹤中的程式。重複呼叫沒有作用，所以暫停鈕連按不會把暫停次數疊加
void FreezePrograms();
void ThawPrograms();

}  // namespace agent
