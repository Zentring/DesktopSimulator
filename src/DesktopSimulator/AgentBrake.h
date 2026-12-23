#pragma once

namespace simulator {

// 使用者對代理程式踩煞車。兩個都在背景執行緒送出請求並立即返回：代理程式一次只處理一個請求，
// 正在做長操作時回應會慢，不能卡住畫面。失敗只記錄；結果由 ActivityMonitor 的下一次輪詢反映到畫面上

// 暫停時代理程式拒絕所有操作（AI 會收到說明），並凍結 AI 啟動的程式，恢復時解凍；其餘程式不受影響
void RequestAgentPause(bool paused);

// 立刻結束代理程式。要等下一次 Child Session 登入，排程工作才會再把它帶起來。AI 已經啟動的程式不受影響
void RequestAgentStop();

// 結束 AI 用 launch_program 啟動的所有程式（含它們開的子行程）；其餘程式不動
void RequestEndAiPrograms();

}  // namespace simulator
