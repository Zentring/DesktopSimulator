#pragma once

#include <string>

namespace agent_client {

// 接在說明後面：這件事要使用者處理，AI 不要重試，否則使用者看起來就是軟體壞了在鬼打牆
inline constexpr char kUserActionNeeded[] =
    " This needs the user, so do not retry or call other tools until the user says it is fixed: tell the user what is wrong and what to do.";

// 診斷是在哪個情境下被要求的：一般的工具呼叫失敗時，沒開模擬器可以建議 AI 自己啟動（start_simulator）；
// 啟動已經試過仍不行時不能再建議，否則 AI 會在「連不上」與「去啟動」之間繞圈
enum class Origin {
    ToolCall,
    AfterStartAttempt,
};

// 模擬器的視窗是否開著
bool IsSimulatorOpen();

// 代理程式連不上時，查出是哪一種情況，回傳給 AI 看的完整說明：發生什麼事、該請使用者做什麼，
// 以及明確叫它別重試。reason 是原本的技術性原因，會接在最前面。
// 不能只丟一句「連不上」：AI 會把它當成暫時性故障而反覆重試，使用者看起來就是軟體壞了在鬼打牆，
// 但這些情況（沒開模擬器、停在登入畫面等密碼、代理程式沒裝）都要人處理，重試沒有用
std::string DescribeAgentUnavailable(const std::string& reason, Origin origin = Origin::ToolCall);

}  // namespace agent_client
