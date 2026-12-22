#pragma once

#include <string>

namespace agent {

// 自己這份執行檔的內容指紋，供模擬器判斷代理程式是不是舊的。
// 要在啟動時就呼叫一次：之後安裝新版會把正在跑的檔案改名挪開，那時再讀原路徑就讀不到了
const std::string& OwnBuildId();

}  // namespace agent
