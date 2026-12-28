#pragma once

#include <windows.h>

#include <functional>
#include <string>

#include "ActivityMonitor.h"
#include "ActivityOverlay.h"
#include "DeviceSkin.h"
#include "DisplayProfile.h"
#include "GestureOverlay.h"
#include <optional>

#include "ListPopup.h"
#include "RdpHost.h"
#include "RdpSessionObserver.h"
#include "SessionShutdownGuard.h"
#include "SettingsWindow.h"
#include "UpdateCheck.h"
#include "ToolbarWindow.h"
#include "TouchController.h"
#include "WindowThunk.h"

namespace simulator {

// 無邊框的裝置外框視窗：外形就是裝置本身，工具列是貼在旁邊的另一個視窗
class MainWindow final : public RdpSessionObserver {
public:
    MainWindow() = default;
    ~MainWindow();

    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;

    HRESULT Create(HINSTANCE instance, int showCommand);

    // RdpSessionObserver
    void OnConnecting() override;
    void OnConnected() override;
    void OnLoginComplete() override;
    void OnDisconnected(long reason) override;
    void OnFatalError(long errorCode) override;
    void OnLogonError(long errorCode) override;

private:
    friend LRESULT CALLBACK ForwardWindowMessage<MainWindow>(HWND, UINT, WPARAM, LPARAM);

    static bool RegisterWindowClass(HINSTANCE instance);

    LRESULT HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT OnCreate();
    LRESULT OnNcHitTest(POINT screenPosition) const;
    void OnSize();
    void OnPaint();
    void OnDpiChanged(const RECT& suggestedBounds);
    void OnDestroy();

    void OnMouseMove(POINT position);
    void OnMouseLeave();
    void OnLeftButtonDown(POINT position);
    void OnLeftButtonUp(POINT position);
    // 客戶區座標換成螢幕座標後交給觸控控制器
    void DragFromFrame(POINT position);

    SkinLayout ComputeLayout() const;
    void ApplyWindowShape();
    void DockToolbar();
    void PlaceActivityOverlay();
    void ApplyActivity();
    void ProtectSessionFromShutdown();
    void UpdateShutdownBlockReason();
    void SuppressStartupAppsIfNeeded();
    void RestoreStartupApps();
    void AttachTouchToSession();
    void ToggleTouchMode(TouchMode mode);
    void ShowTouchMode();
    void ApplyGestureTargets();
    void OfferGestureSetup();
    void TogglePauseAi();
    void ToggleTopmost();
    void CaptureScreenshot();
    void ShowSettings();
    void PaintStatus(HDC deviceContext, const RECT& screen) const;
    void InvalidateWindowsButton();

    void SizeWindowForSession();
    void StartSession();
    void ConnectToSession();
    bool EnableChildSessionsWithConsent();
    void ShowStatus(std::wstring text);
    void RecreateStatusFont();
    void ReleaseStatusFont();

    void ExecuteCommand(ToolbarCommand command);
    void ChooseResolution();
    void ChangeToCustom(const DisplayPreset& preset);
    void ChooseZoom();
    void OfferAgentUpdateIfOutdated(const ActivityState& state);
    void ChangeProfile(const std::function<void(DisplayProfile&)>& change);

    HWND m_window = nullptr;
    HFONT m_statusFont = nullptr;
    std::wstring m_statusText;
    bool m_topmost = false;
    bool m_hasBeenPlaced = false;
    // 空值表示符合螢幕；否則是使用者選的比例，仍受螢幕放得下的上限約束
    std::optional<double> m_zoom;
    bool m_trackingMouseLeave = false;
    WindowsButtonState m_windowsButton;
    DisplayProfile m_profile;
    ToolbarWindow m_toolbarWindow;
    SettingsWindow m_settingsWindow;
    UpdateChecker m_updateChecker;
    ActivityOverlay m_activityOverlay;
    bool m_relaunchPending = false;
    ActivityMonitor m_activityMonitor;
    bool m_loginComplete = false;  // 目前這條連線是否已登入完成
    int m_connectRetries = 0;  // 登入前連線失敗已重試的次數
    bool m_shutdownBlockActive = false;  // 是否已向系統登記「仍在使用中」的關機阻擋原因
    bool m_startupWatchdogLaunched = false;
    bool m_agentUpdateOffered = false;  // 每次執行只問一次，使用者選「稍後」就不要一直打擾
    ListPopup m_resolutionList;
    ListPopup m_zoomList;
    TouchController m_touch;
    GestureOverlay m_gestureOverlay;
    SessionShutdownGuard m_shutdownGuard;
    bool m_startupAppsSuppressed = false;  // 目前是否暫時停用了自動啟動程式，登入穩定後要還原
    RdpHost m_rdpHost;
};

}  // namespace simulator
