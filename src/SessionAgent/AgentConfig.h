#pragma once

#include <windows.h>

#include <string>

namespace agent {

// 使用者設定檔下放代理程式檔案的資料夾；不存在就建立
HRESULT ResolveConfigFolder(std::wstring& folder);

// 把連線資訊寫到使用者設定檔下的 agent.json，供 sessionctl 讀取。先寫暫存檔再改名，
// 讀的人不會看到寫到一半的內容
HRESULT PublishAgentConfig(unsigned short port, const std::string& token, DWORD session);

}  // namespace agent
