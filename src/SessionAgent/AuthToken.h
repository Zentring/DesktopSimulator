#pragma once

#include <windows.h>

#include <string>
#include <string_view>

namespace agent {

// 產生隨機 token（十六進位字串）。每次啟動都換一個，所以舊的設定檔洩漏也沒有用
HRESULT GenerateToken(std::string& token);

// 比對 Authorization 標頭。逐位元組累積差異而不是遇到第一個不同就返回，避免從回應時間推測 token
bool IsAuthorized(std::string_view authorizationHeader, std::string_view expectedToken);

}  // namespace agent
