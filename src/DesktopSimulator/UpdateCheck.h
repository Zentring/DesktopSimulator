#pragma once

#include <windows.h>

#include <memory>
#include <optional>
#include <string>

namespace simulator {

enum class UpdateStatus { NotChecked, Checking, Checked, Failed };

struct UpdateState {
    UpdateStatus status = UpdateStatus::NotChecked;
    std::wstring latestVersion;  // 只有 Checked 才有值
};

// 向 GitHub 查最新發布的版本號（不含開頭的 v）。會連網路，不能在 UI 執行緒呼叫
std::optional<std::wstring> FetchLatestVersion();

// 版本號是「主.次.修」；任一邊解析不出來就視為沒有比較新
bool IsNewerVersion(const std::wstring& candidate, const std::wstring& current);

// 使用者按下「檢查更新」才查，不在背景自己連網。查完對視窗送一則訊息，結果用 Latest() 讀
class UpdateChecker {
public:
    void Check(HWND notifyWindow, UINT notifyMessage);
    UpdateState Latest() const;

    struct Shared;  // 與背景執行緒共用的狀態，定義在 .cpp

private:
    std::shared_ptr<Shared> m_shared;
};

}  // namespace simulator
