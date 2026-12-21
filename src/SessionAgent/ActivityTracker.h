#pragma once

#include <cstdint>
#include <string>

namespace agent {

struct Activity {
    std::string client;
    std::uint64_t idleMilliseconds = 0;
};

// 記下「誰剛剛操作過」。HTTP 伺服器可能多執行緒處理請求，所以內部有鎖
void RecordActivity(const std::string& client);

// 最近一次操作的用戶端與距今毫秒數；從沒有人操作過時 client 是空的
Activity ReadActivity();

}  // namespace agent
