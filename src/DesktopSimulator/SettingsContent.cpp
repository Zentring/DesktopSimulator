#include "SettingsContent.h"

#include <string>

#include "AgentBrake.h"
#include "AiAgentSetup.h"
#include "AiSettings.h"
#include "AppConstants.h"
#include "Clipboard.h"
#include "Dialog.h"
#include "EmbeddedTools.h"
#include "ErrorText.h"
#include "Localization.h"
#include "ReloginOffer.h"
#include "SessionGuard.h"

namespace simulator {
namespace {

using ai_settings::ScreenshotDelivery;

void ShowFailure(HWND owner, TextId format, HRESULT result) {
    const std::wstring text = FormatText(format, FormatHResult(result));
    MessageBoxW(owner, text.c_str(), kMainWindowTitle, MB_OK | MB_ICONWARNING);
}

// 動作失敗時說明原因；成功不提示，結果已直接顯示在卡片上。
// 安裝與更新成功後另外詢問是否重新登入 Child Session，移除不需要
SettingsAction AiAgentAction(HWND owner, TextId label, bool primary, HRESULT (*perform)(), bool needsRelogin) {
    return SettingsAction{Text(label), primary, [owner, perform, needsRelogin] {
                              const HRESULT result = perform();
                              if (FAILED(result)) {
                                  ShowFailure(owner, TextId::AiAgentFailedFormat, result);
                              } else if (needsRelogin) {
                                  OfferRelogin(owner, TextId::ReloginBody);
                              }
                          }};
}

SettingsRow BuildTaskRow(HWND owner, bool taskInstalled) {
    SettingsRow row;
    row.label = Text(TextId::AiAgentRowTask);
    row.value = Text(taskInstalled ? TextId::AiAgentInstalled : TextId::AiAgentNotInstalled);
    if (taskInstalled) {
        row.actions.push_back(AiAgentAction(owner, TextId::AiAgentActionUpdate, true, InstallAiAgent, true));
        row.actions.push_back(AiAgentAction(owner, TextId::AiAgentActionRemove, false, RemoveAiAgent, false));
    } else {
        row.actions.push_back(AiAgentAction(owner, TextId::AiAgentActionInstall, true, InstallAiAgent, true));
    }
    return row;
}

SettingsRow BuildAgentRow(const ActivityState& agent) {
    SettingsRow row;
    row.label = Text(TextId::AiAgentRowAgent);
    if (!agent.runningSession) {
        row.value = Text(TextId::AiAgentNotRunning);
        return row;
    }
    row.value = FormatText(agent.paused ? TextId::AiAgentPausedFormat : TextId::AiAgentRunningFormat, *agent.runningSession);
    row.actions.push_back(SettingsAction{Text(TextId::AiAgentActionEndPrograms), false, [] { RequestEndAiPrograms(); }});
    row.actions.push_back(SettingsAction{Text(TextId::AiAgentActionStop), false, [] { RequestAgentStop(); }});
    return row;
}

std::optional<SettingsRow> BuildToolsRow(HWND owner) {
    ExtractedTools tools;
    if (FAILED(ResolveToolPaths(tools))) {
        return std::nullopt;
    }
    SettingsRow row;
    row.label = Text(TextId::AiAgentRowTools);
    row.value = tools.controlPath;
    const std::wstring path = tools.controlPath;
    row.actions.push_back(SettingsAction{Text(TextId::AiAgentActionCopyPath), false, [owner, path] { CopyTextToClipboard(owner, path); }});
    return row;
}

SettingsRow BuildScreenshotRow(HWND owner, ScreenshotDelivery current) {
    const bool isFile = current == ScreenshotDelivery::File;
    const ScreenshotDelivery other = isFile ? ScreenshotDelivery::Inline : ScreenshotDelivery::File;
    SettingsRow row;
    row.label = Text(TextId::SettingsRowScreenshot);
    row.value = Text(isFile ? TextId::SettingsScreenshotFile : TextId::SettingsScreenshotInline);
    row.description = Text(TextId::SettingsScreenshotBody);
    row.actions.push_back(SettingsAction{Text(isFile ? TextId::SettingsActionUseInline : TextId::SettingsActionUseFile), false,
                                         [owner, other] {
                                             const HRESULT result = ai_settings::WriteScreenshotDelivery(other);
                                             if (FAILED(result)) {
                                                 TraceFailure(L"WriteScreenshotDelivery", result);
                                                 ShowFailure(owner, TextId::SettingsFailedFormat, result);
                                             }
                                         }});
    return row;
}

SettingsRow BuildOverlayRow(HWND owner, bool enabled) {
    SettingsRow row;
    row.label = Text(TextId::SettingsRowOverlay);
    row.value = Text(enabled ? TextId::SettingsOverlayShown : TextId::SettingsOverlayHidden);
    row.actions.push_back(SettingsAction{Text(enabled ? TextId::SettingsActionHideOverlay : TextId::SettingsActionShowOverlay), false,
                                         [owner, enabled] {
                                             const HRESULT result = ai_settings::WriteActivityOverlayEnabled(!enabled);
                                             if (FAILED(result)) {
                                                 TraceFailure(L"WriteActivityOverlayEnabled", result);
                                                 ShowFailure(owner, TextId::SettingsFailedFormat, result);
                                             }
                                         }});
    return row;
}

// 「封鎖／允許」一類的設定共用一種列：預設封鎖，說明只在已封鎖時出現，因為使用者是在這時決定要不要放行
SettingsRow BuildBlockRow(HWND owner, TextId label, TextId note, bool blocked, HRESULT (*write)(bool)) {
    SettingsRow row;
    row.label = Text(label);
    row.value = Text(blocked ? TextId::SettingsValueBlocked : TextId::SettingsValueAllowed);
    if (blocked) {
        row.description = Text(note);
    }
    row.actions.push_back(SettingsAction{Text(blocked ? TextId::SettingsActionAllow : TextId::SettingsActionBlock), false,
                                         [owner, blocked, write] {
                                             const HRESULT result = write(!blocked);
                                             if (FAILED(result)) {
                                                 TraceFailure(L"WriteBlockSetting", result);
                                                 ShowFailure(owner, TextId::SettingsFailedFormat, result);
                                             }
                                         }});
    return row;
}

std::optional<SettingsRow> BuildFolderRow(ScreenshotDelivery current) {
    std::wstring folder;
    if (current != ScreenshotDelivery::File || FAILED(ai_settings::ResolveScreenshotFolder(folder, false))) {
        return std::nullopt;
    }
    SettingsRow row;
    row.label = Text(TextId::SettingsRowFolder);
    row.value = folder;
    return row;
}

}  // namespace

std::vector<SettingsSection> BuildSettingsSections(HWND owner, const ActivityState& agent) {
    const bool taskInstalled = IsAiAgentInstalled();
    const ScreenshotDelivery delivery = ai_settings::ReadScreenshotDelivery();

    SettingsSection ai;
    ai.heading = Text(TextId::TooltipAiAgent);
    ai.intro = Text(TextId::AiAgentInstallBody);
    ai.rows.push_back(BuildTaskRow(owner, taskInstalled));
    ai.rows.push_back(BuildAgentRow(agent));
    if (taskInstalled) {
        if (std::optional<SettingsRow> tools = BuildToolsRow(owner)) {
            ai.rows.push_back(std::move(*tools));
        }
    }
    ai.rows.push_back(BuildOverlayRow(owner, ai_settings::ReadActivityOverlayEnabled()));
    ai.rows.push_back(BuildScreenshotRow(owner, delivery));
    if (std::optional<SettingsRow> folder = BuildFolderRow(delivery)) {
        ai.rows.push_back(std::move(*folder));
    }

    SettingsSection session;
    session.heading = Text(TextId::SettingsSectionSession);
    session.rows.push_back(BuildBlockRow(owner, TextId::SettingsRowShutdown, TextId::SettingsShutdownNote,
                                         ai_settings::ReadSessionShutdownBlocked(), ai_settings::WriteSessionShutdownBlocked));
    session.rows.push_back(BuildBlockRow(owner, TextId::SettingsRowStartupApps, TextId::SettingsStartupNote,
                                         ai_settings::ReadStartupAppsBlocked(), ai_settings::WriteStartupAppsBlocked));
    return {std::move(ai), std::move(session)};
}

}  // namespace simulator
