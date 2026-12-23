#pragma once

#include <windows.h>

#include <unordered_set>

namespace simulator {

// Child Session 裡按「關機」或「重新啟動」會作用到整台主機，初次使用的人容易誤按。
// 作法是把該工作階段內各行程權杖的關機權限拿掉：不寫登錄（Child Session 與真桌面共用同一份 HKCU，
// 寫了會連真桌面一起改），也沒有需要還原的狀態。權限一旦移除就拿不回來，所以「允許」要等
// Child Session 重新登入才生效。以系統管理員身分另外執行的程式用的是另一個權杖，不在防護範圍，
// 這是防止誤按，不是安全邊界
class SessionShutdownGuard {
public:
    // 對指定工作階段內尚未處理過的行程拿掉關機權限；可重複呼叫，新啟動的行程會在下一次被處理
    void Apply(DWORD sessionId);

private:
    DWORD m_sessionId = 0;
    // 已處理（或確定無法處理）的行程，避免每次都重試；行程結束後會從這裡清掉，以免行程編號被重複使用而漏掉
    std::unordered_set<DWORD> m_handledProcesses;
};

}  // namespace simulator
