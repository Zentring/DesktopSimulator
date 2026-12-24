#pragma once

#include <windows.h>

#include <memory>

#include "TwoFingerGesture.h"

namespace simulator {

// 把雙指手勢依序送給 Child Session 內的代理程式。HTTP 在背景執行緒上做，輸入訊息不必等回應。
// 按住不動時定期重送目前位置，否則系統會當作接觸點失聯而取消
class GestureSender {
public:
    GestureSender() = default;
    ~GestureSender();

    GestureSender(const GestureSender&) = delete;
    GestureSender& operator=(const GestureSender&) = delete;

    // 送出失敗時對 notifyWindow 送一則 notifyMessage
    void Start(HWND notifyWindow, UINT notifyMessage);

    void Press(const FingerPair& fingers);
    void Move(const FingerPair& fingers);
    void Release();

    struct Shared;  // 與背景執行緒共用的狀態，定義在 .cpp

private:
    std::shared_ptr<Shared> m_shared;
};

}  // namespace simulator
