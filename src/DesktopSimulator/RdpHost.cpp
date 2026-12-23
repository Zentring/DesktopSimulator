#include "RdpHost.h"

#include <iterator>

#include "AppConstants.h"
#include "ErrorText.h"
#include "RdpEventSink.h"

namespace simulator {

RdpHost::~RdpHost() {
    Destroy();
}

HRESULT RdpHost::Create(HWND parentWindow, RdpSessionObserver& observer) {
    HRESULT result = CreateControl(parentWindow);
    if (FAILED(result)) {
        return result;
    }
    return AttachEventSink(observer);
}

HRESULT RdpHost::CreateControl(HWND parentWindow) {
    RECT initialBounds{};
    m_hostWindow.Create(parentWindow, initialBounds, nullptr,
                        WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN);
    if (m_hostWindow.m_hWnd == nullptr) {
        return Traced(LastErrorAsHResult(), L"CAxWindow::Create");
    }

    ATL::CComPtr<IUnknown> control;
    HRESULT result = Traced(m_hostWindow.CreateControlEx(kRdpClientClsid, nullptr, nullptr, &control),
                            L"CreateControlEx");
    if (FAILED(result)) {
        return result;
    }
    // 要求 IMsRdpClient9 而不是更新的 10：用到的方法都在 9 以內（UpdateSessionDisplaySettings 是 9 才有），
    // 而 Windows 8.1 的控制項類別雖然標著 version 10，卻只實作到 9，要求 10 會得到 E_NOINTERFACE
    return Traced(control.QueryInterface(&m_client), L"QueryInterface(IMsRdpClient9)");
}

HRESULT RdpHost::AttachEventSink(RdpSessionObserver& observer) {
    ATL::CComPtr<IConnectionPointContainer> container;
    HRESULT result = Traced(m_client.QueryInterface(&container), L"QueryInterface(IConnectionPointContainer)");
    if (FAILED(result)) {
        return result;
    }

    result = Traced(container->FindConnectionPoint(DIID_IMsTscAxEvents, &m_eventConnectionPoint),
                    L"FindConnectionPoint");
    if (FAILED(result)) {
        return result;
    }

    // 連接點在 Advise 時會自行 AddRef，這裡的參考在離開函式時釋放
    ATL::CComPtr<RdpEventSink> sink(new RdpEventSink(observer));
    return Traced(m_eventConnectionPoint->Advise(sink, &m_eventCookie), L"Advise");
}

void RdpHost::DetachEventSink() {
    if (m_eventConnectionPoint && m_eventCookie != 0) {
        Traced(m_eventConnectionPoint->Unadvise(m_eventCookie), L"Unadvise");
    }
    m_eventCookie = 0;
    m_eventConnectionPoint.Release();
}

HRESULT RdpHost::ConnectToChildSession(int sessionWidth, int sessionHeight) {
    if (!IsCreated()) {
        return E_UNEXPECTED;
    }

    HRESULT result = ApplyConnectionSettings(sessionWidth, sessionHeight);
    if (FAILED(result)) {
        return result;
    }
    result = ApplyExtendedSettings();
    if (FAILED(result)) {
        return result;
    }
    return Traced(m_client->Connect(), L"Connect");
}

HRESULT RdpHost::ApplyConnectionSettings(int sessionWidth, int sessionHeight) {
    ATL::CComBSTR server(kChildSessionServer);
    HRESULT result = Traced(m_client->put_Server(server), L"put_Server");
    if (FAILED(result)) {
        return result;
    }

    result = Traced(m_client->put_DesktopWidth(sessionWidth & kEvenWidthMask), L"put_DesktopWidth");
    if (FAILED(result)) {
        return result;
    }
    result = Traced(m_client->put_DesktopHeight(sessionHeight), L"put_DesktopHeight");
    if (FAILED(result)) {
        return result;
    }

    ATL::CComPtr<IMsRdpClientAdvancedSettings8> advancedSettings;
    result = Traced(m_client->get_AdvancedSettings9(&advancedSettings), L"get_AdvancedSettings9");
    if (FAILED(result)) {
        return result;
    }

    // Child Session 強制要求 CredSSP，關閉時 Connect 會回報 E_INVALIDARG
    result = Traced(advancedSettings->put_EnableCredSspSupport(VARIANT_TRUE), L"put_EnableCredSspSupport");
    if (FAILED(result)) {
        return result;
    }
    result = Traced(advancedSettings->put_SmartSizing(VARIANT_TRUE), L"put_SmartSizing");
    if (FAILED(result)) {
        return result;
    }
    result = ApplyVisualEffectSettings(*advancedSettings);
    if (FAILED(result)) {
        return result;
    }
    return ApplyKeyboardSettings();
}

HRESULT RdpHost::ApplyVisualEffectSettings(IMsRdpClientAdvancedSettings8& settings) {
    // 連線走本機迴路，沒有節省頻寬的理由；關掉自動偵測並固定為 LAN，效果才不會被降級
    HRESULT result = Traced(settings.put_BandwidthDetection(VARIANT_FALSE), L"put_BandwidthDetection");
    if (FAILED(result)) {
        return result;
    }
    result = Traced(settings.put_NetworkConnectionType(kConnectionTypeLan), L"put_NetworkConnectionType");
    if (FAILED(result)) {
        return result;
    }
    return Traced(settings.put_PerformanceFlags(kSessionPerformanceFlags), L"put_PerformanceFlags");
}

HRESULT RdpHost::ApplyKeyboardSettings() {
    ATL::CComPtr<IMsRdpClientSecuredSettings> securedSettings;
    HRESULT result = Traced(m_client->get_SecuredSettings2(&securedSettings), L"get_SecuredSettings2");
    if (FAILED(result)) {
        return result;
    }
    return Traced(securedSettings->put_KeyboardHookMode(kKeyboardHookModeRemote), L"put_KeyboardHookMode");
}

HRESULT RdpHost::ApplyExtendedSettings() {
    ATL::CComPtr<IMsRdpExtendedSettings> extendedSettings;
    HRESULT result = Traced(m_client.QueryInterface(&extendedSettings), L"QueryInterface(IMsRdpExtendedSettings)");
    if (FAILED(result)) {
        return result;
    }

    result = EnableProperty(*extendedSettings, kConnectToChildSessionProperty);
    if (FAILED(result)) {
        return result;
    }
    // 觸控或滑鼠操作後，遠端會回報它自己的游標位置，用戶端若照做就會把本機游標搬走，
    // 與使用者的真滑鼠互相拉扯
    return EnableProperty(*extendedSettings, kIgnoreServerMouseMovesProperty);
}

HRESULT RdpHost::EnableProperty(IMsRdpExtendedSettings& settings, const wchar_t* propertyName) {
    ATL::CComBSTR name(propertyName);
    ATL::CComVariant enabled(true);
    const std::wstring operation = std::wstring(L"put_Property(") + propertyName + L")";
    return Traced(settings.put_Property(name, &enabled), operation);
}

HWND RdpHost::FindInputWindow() const {
    if (m_hostWindow.m_hWnd == nullptr) {
        return nullptr;
    }

    HWND found = nullptr;
    EnumChildWindows(
        m_hostWindow.m_hWnd,
        [](HWND window, LPARAM result) -> BOOL {
            wchar_t className[kWindowClassNameCapacity]{};
            if (GetClassNameW(window, className, kWindowClassNameCapacity) > 0 &&
                wcscmp(className, kRdpInputWindowClassName) == 0) {
                *reinterpret_cast<HWND*>(result) = window;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&found));
    return found;
}

bool RdpHost::IsConnected() {
    if (!m_client) {
        return false;
    }
    short connectedState = 0;
    if (FAILED(Traced(m_client->get_Connected(&connectedState), L"get_Connected"))) {
        return false;
    }
    return connectedState == kRdpConnectedState;
}

void RdpHost::DisconnectIfConnected() {
    if (IsConnected()) {
        Traced(m_client->Disconnect(), L"Disconnect");
    }
}

HRESULT RdpHost::UpdateDisplay(const SessionDisplay& display) {
    if (!IsConnected()) {
        return E_UNEXPECTED;
    }
    return Traced(m_client->UpdateSessionDisplaySettings(display.width, display.height,
                                                         display.physicalWidthMillimeters,
                                                         display.physicalHeightMillimeters,
                                                         display.orientationDegrees, display.desktopScalePercent,
                                                         display.deviceScalePercent),
                  L"UpdateSessionDisplaySettings");
}

HRESULT RdpHost::PressWindowsKey() {
    if (!IsConnected()) {
        return E_UNEXPECTED;
    }

    ATL::CComPtr<IMsRdpClientNonScriptable> nonScriptable;
    HRESULT result = Traced(m_client.QueryInterface(&nonScriptable), L"QueryInterface(IMsRdpClientNonScriptable)");
    if (FAILED(result)) {
        return result;
    }

    // 按下與放開要在同一次呼叫送出，才不會被使用者本機的按鍵打斷。
    // 實測 SendKeys 收的是掃描碼本身（擴充鍵加 0x100），而不是文件所稱的 WM_KEYDOWN lParam 排列
    constexpr LONG kWindowsKeyData = kScanCodeLeftWindows | kScanCodeExtendedBit;
    VARIANT_BOOL keyIsUp[] = {VARIANT_FALSE, VARIANT_TRUE};
    LONG keyData[] = {kWindowsKeyData, kWindowsKeyData};
    return Traced(nonScriptable->SendKeys(static_cast<LONG>(std::size(keyData)), keyIsUp, keyData), L"SendKeys");
}

void RdpHost::Destroy() {
    // 先退訂事件，避免斷線回呼打到已經開始解構的視窗
    DetachEventSink();
    DisconnectIfConnected();
    m_client.Release();
    if (m_hostWindow.m_hWnd != nullptr) {
        m_hostWindow.DestroyWindow();
    }
}

std::wstring RdpHost::DescribeDisconnectReason(long reason) {
    if (!m_client) {
        return {};
    }

    ATL::CComBSTR description;
    const HRESULT result = Traced(m_client->GetErrorDescription(static_cast<UINT>(reason),
                                                                static_cast<UINT>(ExtendedDisconnectCode()), &description),
                                  L"GetErrorDescription");
    if (FAILED(result) || description.m_str == nullptr) {
        return {};
    }
    return std::wstring(description.m_str, description.Length());
}

long RdpHost::ExtendedDisconnectCode() {
    if (!m_client) {
        return 0;
    }
    ExtendedDisconnectReasonCode extendedReason = exDiscReasonNoInfo;
    if (FAILED(Traced(m_client->get_ExtendedDisconnectReason(&extendedReason), L"get_ExtendedDisconnectReason"))) {
        return 0;
    }
    return static_cast<long>(extendedReason);
}

bool RdpHost::DisconnectedBecauseOfLogoff() {
    const long extendedCode = ExtendedDisconnectCode();
    return extendedCode == exDiscReasonAPIInitiatedLogoff || extendedCode == exDiscReasonLogoffByUser;
}

bool RdpHost::IsCreated() const {
    return m_client != nullptr;
}

void RdpHost::FocusInput() {
    // 承載視窗收到焦點時會交給控制項（UI 啟用），遠端才會收到本機的鍵盤輸入與 SendKeys
    if (m_hostWindow.m_hWnd != nullptr && IsWindowVisible(m_hostWindow.m_hWnd)) {
        SetFocus(m_hostWindow.m_hWnd);
    }
}

void RdpHost::SetVisible(bool visible) {
    if (m_hostWindow.m_hWnd != nullptr) {
        m_hostWindow.ShowWindow(visible ? SW_SHOW : SW_HIDE);
    }
}

void RdpHost::MoveTo(const RECT& bounds) {
    if (m_hostWindow.m_hWnd != nullptr) {
        m_hostWindow.MoveWindow(bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top);
    }
}

}  // namespace simulator
