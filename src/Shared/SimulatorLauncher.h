#pragma once

#include <string>

namespace agent_client {

struct StartOutcome {
    bool ready = false;
    // 給 AI 看的結果：成功時是代理程式的回應，失敗時說明原因與該請使用者做什麼
    std::string message;
};

// 讓 AI 自己把模擬器叫起來：沒開就用上次記下的路徑啟動，然後等代理程式連上。
// 能自動做的只有啟動；連線時 Windows 要使用者輸入密碼，那一步只有人辦得到，等不到時回傳的說明會叫 AI 停下來告訴使用者
StartOutcome StartSimulator();

}  // namespace agent_client
