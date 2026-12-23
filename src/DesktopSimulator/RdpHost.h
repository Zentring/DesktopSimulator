#pragma once

#include "RdpImport.h"

#include <atlhost.h>
#include <atlwin.h>

#include <string>

#include "DisplayProfile.h"
#include "RdpSessionObserver.h"

namespace simulator {

// 以 ATL 承載 RDP ActiveX 控制項，負責連線到本機的 Child Session
class RdpHost {
public:
    RdpHost() = default;
    ~RdpHost();

    RdpHost(const RdpHost&) = delete;
    RdpHost& operator=(const RdpHost&) = delete;

    HRESULT Create(HWND parentWindow, RdpSessionObserver& observer);
    HRESULT ConnectToChildSession(int sessionWidth, int sessionHeight);
    void Destroy();

    // 連線後變更解析度、實體尺寸、方向與縮放
    HRESULT UpdateDisplay(const SessionDisplay& display);

    // 對遠端工作階段按一下左 Windows 鍵
    HRESULT PressWindowsKey();
    bool IsConnected();

    // 控制項內部接收輸入的視窗，連線前不存在，找不到時回傳 nullptr
    HWND FindInputWindow() const;

    // 承載控制項的視窗，畫面由它顯示
    HWND WindowHandle() const { return m_hostWindow.m_hWnd; }

    // 回傳系統對斷線原因的說明，取不到時回傳空字串
    std::wstring DescribeDisconnectReason(long reason);
    // 斷線的延伸原因碼，同一個基本原因下用來分辨細節；取不到時回傳 0
    long ExtendedDisconnectCode();
    // 這次斷線是因為 Child Session 被登出（自己登出，或被管理員、系統、其他程式登出）。
    // 基本原因碼只能分辨「使用者自己」與「伺服器端」，登出要看延伸碼
    bool DisconnectedBecauseOfLogoff();

    bool IsCreated() const;
    void SetVisible(bool visible);
    // 把鍵盤焦點交給遠端畫面
    void FocusInput();
    void MoveTo(const RECT& bounds);

private:
    HRESULT CreateControl(HWND parentWindow);
    HRESULT AttachEventSink(RdpSessionObserver& observer);
    void DetachEventSink();
    HRESULT ApplyConnectionSettings(int sessionWidth, int sessionHeight);
    HRESULT ApplyKeyboardSettings();
    static HRESULT ApplyVisualEffectSettings(IMsRdpClientAdvancedSettings8& settings);
    HRESULT ApplyExtendedSettings();
    static HRESULT EnableProperty(IMsRdpExtendedSettings& settings, const wchar_t* propertyName);
    void DisconnectIfConnected();

    ATL::CAxWindow m_hostWindow;
    ATL::CComPtr<IMsRdpClient9> m_client;
    ATL::CComPtr<IConnectionPoint> m_eventConnectionPoint;
    DWORD m_eventCookie = 0;
};

}  // namespace simulator
