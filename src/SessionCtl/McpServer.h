#pragma once

namespace mcp {

// 以 stdio 提供 MCP 伺服器：每行一則 JSON-RPC 訊息，stdout 只能放協定訊息（診斷一律寫 stderr）。
// 用戶端關閉 stdin 時結束，回傳結束碼
int RunServer();

}  // namespace mcp
