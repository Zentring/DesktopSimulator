#pragma once

#include <string_view>

namespace agent {

// 在使用者設定檔的 agent.log 追加一行，供事後查問題。代理程式沒有視窗也沒有主控台，
// 失敗時只靠除錯輸出，沒人看得到。記錄本身出錯就放棄，不能讓記錄拖垮代理程式
void LogAgentEvent(std::wstring_view message);

}  // namespace agent
