#pragma once

#include <windows.h>

#include <memory>
#include <optional>
#include <string>

namespace simulator {

// 代理程式回報的狀態：它在不在跑（在哪個 Session）、有沒有 AI 在操作，以及是誰。
// 代理程式沒回應時 runningSession 是空的
struct ActivityState {
    std::optional<int> runningSession;
    bool active = false;
    bool paused = false;  // 使用者按了「暫停 AI」
    std::string client;
    std::string agentBuild;  // 代理程式的內容指紋；舊版代理程式不回報，是空的
    bool operator==(const ActivityState&) const = default;
};

// 背景執行緒定期問代理程式 /activity。連不上代理程式要等約兩秒才會失敗，所以這類查詢一律放在這裡，
// 其他地方（例如設定視窗）只讀 Latest() 的結果。狀態改變時才對視窗送一則訊息，讀取結果用 Latest()。
// 輪詢不在 UI 執行緒做：代理程式一次只處理一個請求，長時間的操作會讓回應拖很久，不能卡住畫面
class ActivityMonitor {
public:
    ActivityMonitor() = default;
    ~ActivityMonitor();

    ActivityMonitor(const ActivityMonitor&) = delete;
    ActivityMonitor& operator=(const ActivityMonitor&) = delete;

    void Start(HWND notifyWindow, UINT notifyMessage);
    void Stop();

    ActivityState Latest() const;

    struct Shared;  // 與背景執行緒共用的狀態，定義在 .cpp

private:
    std::shared_ptr<Shared> m_shared;
};

}  // namespace simulator
