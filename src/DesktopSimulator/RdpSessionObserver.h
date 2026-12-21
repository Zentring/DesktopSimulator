#pragma once

namespace simulator {

// RDP 控制項的事件都在建立控制項的 UI 執行緒上回呼
class RdpSessionObserver {
public:
    virtual ~RdpSessionObserver() = default;

    virtual void OnConnecting() = 0;
    virtual void OnConnected() = 0;
    virtual void OnLoginComplete() = 0;
    virtual void OnDisconnected(long reason) = 0;
    virtual void OnFatalError(long errorCode) = 0;
    virtual void OnLogonError(long errorCode) = 0;
};

}  // namespace simulator
