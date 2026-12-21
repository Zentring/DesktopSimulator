#pragma once

namespace session_guard {

// 代理程式只該在 Child Session 內執行，否則 AI 會操作到使用者真正在用的桌面。
// 以正面特徵辨識，而不是「不是主控台就算」：使用者若本身就是遠端連線進來工作（遠端桌面、雲端電腦），
// 他的主 session 也不是主控台。Child Session 是本機自己用 RDP 連自己，所以協定是 RDP，
// 而且用戶端名稱就是這台電腦的名稱；從別台電腦連進來的 session，用戶端名稱是那台電腦的
bool IsRunningInChildSession();

}  // namespace agent
