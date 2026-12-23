#pragma once

namespace agent {

// 使用者按了「暫停 AI」後為 true。HTTP 伺服器可能多執行緒處理請求，所以是原子旗標。
// 代理程式重新啟動時一律是未暫停
void SetPaused(bool paused);
bool IsPaused();

}  // namespace agent
