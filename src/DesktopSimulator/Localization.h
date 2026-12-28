#pragma once

#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace simulator {

enum class Language {
    English,
    TraditionalChinese,
    SimplifiedChinese,
    Japanese,
    Korean,
    Spanish,
    French,
    German,
    BrazilianPortuguese,
    Russian,
    Count,
};

// 畫面上所有會變動的文字。名稱以 Format 結尾的是 std::format 的格式字串
enum class TextId {
    StatusConnecting,
    ShutdownBlockReason,
    DisplayPresetFormat,
    TooltipClose,
    TooltipMinimize,
    TooltipTopmost,
    TooltipTouch,
    TooltipRotateClockwise,
    TooltipRotateCounterClockwise,
    TooltipResolution,
    CustomResolutionItem,
    CustomResolutionHeading,
    CustomResolutionTag,
    CustomResolutionWidth,
    CustomResolutionHeight,
    CustomResolutionScale,
    CustomResolutionInches,
    CustomResolutionApply,
    CustomResolutionRangeFormat,
    TooltipScreenshot,
    TooltipAiAgent,
    TooltipPauseAi,
    ScreenshotFileNamePrefix,
    ScreenshotFailedFormat,
    StatusDisconnectedFormat,
    StatusFatalErrorFormat,
    StatusLogonErrorFormat,
    StatusDetailSeparator,
    StatusConnectFailedFormat,
    StatusInitFailedFormat,
    ResolutionChangeFailedFormat,
    StatusRemoteDesktopDisabled,
    StatusChildSessionsDisabled,
    ChildSessionSetupHeading,
    ChildSessionSetupBody,
    ChildSessionSetupEnable,
    DialogCancel,
    ChildSessionSetupFailedFormat,
    StatusPrerequisiteCheckFailed,
    StartupFailureFormat,
    StartupInsideChildSession,
    OverlayActingFormat,
    SettingsRowOverlay,
    SettingsOverlayShown,
    SettingsOverlayHidden,
    SettingsActionShowOverlay,
    SettingsActionHideOverlay,
    SettingsSectionSession,
    SettingsRowShutdown,
    SettingsValueBlocked,
    SettingsValueAllowed,
    SettingsShutdownNote,
    SettingsRowStartupApps,
    SettingsStartupNote,
    SettingsActionBlock,
    SettingsActionAllow,
    ReloginHeading,
    ReloginBody,
    AgentOutdatedBody,
    ReloginConfirm,
    ReloginLater,
    ReloginFailedFormat,
    RelaunchFailedFormat,
    TooltipZoom,
    ZoomFit,
    DialogClose,
    AiAgentRowTask,
    AiAgentRowAgent,
    AiAgentRowTools,
    AiAgentInstalled,
    AiAgentNotInstalled,
    AiAgentRunningFormat,
    AiAgentPausedFormat,
    AiAgentNotRunning,
    AiAgentInstallBody,
    AiAgentActionInstall,
    AiAgentActionUpdate,
    AiAgentActionRemove,
    AiAgentActionStop,
    AiAgentActionEndPrograms,
    AiAgentActionCopyPath,
    AiAgentFailedFormat,
    TooltipSettings,
    SettingsRowScreenshot,
    SettingsRowFolder,
    SettingsScreenshotInline,
    SettingsScreenshotFile,
    SettingsScreenshotBody,
    SettingsActionUseFile,
    SettingsActionUseInline,
    SettingsFailedFormat,
    TooltipPinchZoom,
    TooltipRotateGesture,
    GestureSetupHeading,
    GestureSetupBody,
    SettingsSectionAbout,
    SettingsRowVersion,
    SettingsVersionDevelopment,
    SettingsActionDownload,
    SettingsActionCheckUpdate,
    SettingsRowLatestVersion,
    SettingsUpdateChecking,
    SettingsUpdateNone,
    SettingsUpdateFailed,
    Count,
};

inline constexpr std::size_t kLanguageCount = static_cast<std::size_t>(Language::Count);
inline constexpr std::size_t kTextCount = static_cast<std::size_t>(TextId::Count);

// 依 Windows「語言」設定的顯示語言順序，取第一個有支援的；都沒有就用英文
Language DetectSystemLanguage();

// 命令列的 --lang=<標籤>（例如 --lang=ja、--lang=zh-TW），未指定或無法辨識時回傳空值
std::optional<Language> ParseLanguageArgument(std::wstring_view commandLine);

// 在建立任何視窗之前呼叫一次
void SetLanguage(Language language);

const wchar_t* Text(TextId id);

template <typename... Arguments>
std::wstring FormatText(TextId id, Arguments... arguments) {
    return std::vformat(Text(id), std::make_wformat_args(arguments...));
}

}  // namespace simulator
