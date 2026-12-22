#include "ReloginOffer.h"

#include <optional>
#include <string>

#include "AppConstants.h"
#include "Dialog.h"
#include "ErrorText.h"
#include "Relaunch.h"
#include "SessionGuard.h"

namespace simulator {
namespace {

void ShowFailure(HWND owner, TextId format, HRESULT result) {
    const std::wstring text = FormatText(format, FormatHResult(result));
    MessageBoxW(owner, text.c_str(), kMainWindowTitle, MB_OK | MB_ICONWARNING);
}

}  // namespace

bool OfferRelogin(HWND owner, TextId body) {
    const std::optional<session_guard::ChildSessionInfo> session = session_guard::FindChildSession();
    if (!session) {
        return false;
    }
    const ConfirmDialogContent question{Text(TextId::ReloginHeading), Text(body), Text(TextId::ReloginConfirm),
                                        Text(TextId::ReloginLater)};
    if (!ShowConfirmDialog(owner, question)) {
        return true;
    }
    const HRESULT logoff = session_guard::LogoffSession(session->id);
    if (FAILED(logoff)) {
        ShowFailure(owner, TextId::ReloginFailedFormat, logoff);
        return true;
    }
    const HRESULT relaunch = LaunchSelfAfterExit();
    if (FAILED(relaunch)) {
        ShowFailure(owner, TextId::RelaunchFailedFormat, relaunch);
        return true;
    }
    // 不自己關視窗：Session 真正結束時模擬器會收到斷線事件而自行關閉，新的模擬器就在等這一刻。
    // 登出是從外面發起的，斷線原因不一定與使用者在 Session 內登出相同，所以通知主視窗「這次斷線就是要關閉」
    PostMessageW(owner, kRelaunchPendingMessage, 0, 0);
    return true;
}

}  // namespace simulator
