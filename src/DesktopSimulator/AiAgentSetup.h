#pragma once

#include <windows.h>

#include <string_view>

namespace simulator {

// 登入時啟動 SessionAgent 的排程工作是否已安裝；查不到時視為未安裝，原因已記錄
bool IsAiAgentInstalled();

// 安裝或更新：解出內嵌的工具並註冊登入工作
HRESULT InstallAiAgent();

HRESULT RemoveAiAgent();

// 已安裝 AI 控制時，讓安裝內容跟上目前這份模擬器：工具換成內嵌的版本、模擬器自己也複製一份進去
// （內容相同就不動）。舊版使用者換了新版模擬器，不必再去設定視窗按更新，AI 用的 sessionctl 與它叫起的
// 模擬器就是新的。沒安裝就不動，不替沒用 AI 的人留下檔案
void RefreshAiInstall();

bool IsHeadlessInstallRequested(std::wstring_view commandLine);

// 不開視窗安裝並回傳結束碼（0 成功）。結果文字寫到標準輸出（有被導向時），方便呼叫它的 AI 工具讀取
int RunHeadlessInstall();

}  // namespace simulator
