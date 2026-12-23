#pragma once

#include <windows.h>

namespace simulator {

// 讓 Child Session 登入時不要執行使用者的自動啟動程式（Run 登錄、啟動資料夾）。這些是 explorer 在登入後
// 幾秒內依使用者設定執行的，而 Child Session 與真桌面共用同一份 HKCU，所以只能「連線前暫時改設定、
// 登入完成後還原」。
//
// 改的是工作管理員「啟動」分頁按「停用」時寫的 HKCU\...\Explorer\StartupApproved（Run、Run32、StartupFolder）：
// 一般使用者就能寫，對 HKCU 與 HKLM 的 Run 項目和啟動資料夾都有效。不用 DisableCurrentUserRun 這類原則，
// 因為 Policies 機碼只有系統管理員能寫。只涵蓋連線當下已存在的項目，不涵蓋 RunOnce、排程工作與 Store 的啟動工作。
// 改設定前會先把原值寫進備份檔，程式當機沒還原時，下次呼叫 EndStartupAppsSuppression 會補還原

// 把目前所有啟動項目標成停用；失敗時已還原已改的部分
HRESULT BeginStartupAppsSuppression();

// 還原原值並刪除備份；沒有備份（沒套用過，或已還原）時什麼都不做，所以啟動時也用它做當機後的補還原
void EndStartupAppsSuppression();

}  // namespace simulator
