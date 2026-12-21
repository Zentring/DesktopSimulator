#pragma once

#include <windows.h>
#include <wtsapi32.h>

#include <optional>

namespace session_guard {

// 代理程式只該在 Child Session 內執行，否則 AI 會操作到使用者真正在用的桌面。
// 以正面特徵辨識，而不是「不是主控台就算」：使用者若本身就是遠端連線進來工作（遠端桌面、雲端電腦），
// 他的主 session 也不是主控台。Child Session 是本機自己用 RDP 連自己，所以協定是 RDP，
// 而且用戶端名稱就是這台電腦的名稱；從別台電腦連進來的 session，用戶端名稱是那台電腦的
bool IsRunningInChildSession();

struct ChildSessionInfo {
    DWORD id = 0;
    WTS_CONNECTSTATE_CLASS state = WTSDown;
    // 使用者名稱不是空的才算登入；停在 Windows 登入畫面（等密碼或 PIN）時是空的
    bool signedIn = false;
    // 登入距今幾秒；沒登入或查不到時是最大值
    ULONGLONG secondsSinceLogon = ULLONG_MAX;
};

// 這台電腦上目前的 Child Session（用 IsRunningInChildSession 同一套特徵辨識）；一般權限就查得到。沒有時回傳空值
std::optional<ChildSessionInfo> FindChildSession();

// 登出指定的 Session（不強制：有程式不讓關時，Windows 會在那個 Session 裡詢問，不會遺失未存的資料）。
// 一般權限即可登出自己的 Child Session；只是發起登出就返回，不等它結束
HRESULT LogoffSession(DWORD sessionId);

}  // namespace session_guard
