#pragma once

#include <string>

namespace agent_client {

// 代理程式連不上時，查出是哪一種情況，回傳給 AI 看的完整說明：發生什麼事、該請使用者做什麼，
// 以及明確叫它別重試。reason 是原本的技術性原因，會接在最前面。
// 不能只丟一句「連不上」：AI 會把它當成暫時性故障而反覆重試，使用者看起來就是軟體壞了在鬼打牆，
// 但這些情況（沒開模擬器、停在登入畫面等密碼、代理程式沒裝）都要人處理，重試沒有用
std::string DescribeAgentUnavailable(const std::string& reason);

}  // namespace agent_client
