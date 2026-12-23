#pragma once

#include <windows.h>

namespace simulator {

// 尺寸單位為 DIP（96 DPI 下等於像素），繪製時再依視窗 DPI 換算

// 裝置外框：Win8 平板樣式，四邊等寬的實心黑框
inline constexpr int kBezelThicknessDips = 28;
// 放 Windows 實體鍵的那一邊要容納按鍵，比其他三邊厚
inline constexpr int kWindowsButtonEdgeThicknessDips = 44;
// 圓角橢圓的直徑（GDI 的 RoundRect 與 CreateRoundRectRgn 都以直徑指定）
inline constexpr int kBezelCornerDiameterDips = 36;
inline constexpr int kCameraDiameterDips = 8;

// 外框上的 Windows 實體鍵：命中範圍沿著邊的長度，與標誌尺寸
inline constexpr int kWindowsButtonLengthDips = 56;
inline constexpr int kWindowsLogoSizeDips = 14;
inline constexpr int kWindowsLogoGapDips = 2;

// 工具列視窗
inline constexpr int kToolbarWidthDips = 56;
inline constexpr int kToolbarPaddingDips = 8;
inline constexpr int kToolbarDockGapDips = 10;
inline constexpr int kToolbarCornerDiameterDips = 20;
inline constexpr int kToolbarButtonSizeDips = 40;
inline constexpr int kToolbarButtonGapDips = 6;
inline constexpr int kToolbarGroupGapDips = 14;
inline constexpr int kToolbarButtonCornerDips = 6;
inline constexpr int kGlyphFontHeightDips = 22;

inline constexpr int kTooltipPaddingXDips = 10;
inline constexpr int kTooltipPaddingYDips = 6;
inline constexpr int kTooltipCornerDiameterDips = 10;
inline constexpr int kTooltipAnchorGapDips = 8;

inline constexpr int kListPaddingXDips = 12;
inline constexpr int kListPaddingYDips = 6;
inline constexpr int kListInsetDips = 4;  // 項目反白與清單邊緣的間距
inline constexpr int kListItemHeightDips = 32;
inline constexpr int kListCheckColumnDips = 24;
inline constexpr int kListCheckFontHeightDips = 16;
inline constexpr int kListCornerDiameterDips = 12;

inline constexpr int kDialogWidthDips = 440;
inline constexpr int kDialogPaddingDips = 24;
inline constexpr int kDialogCornerDiameterDips = 16;
inline constexpr int kDialogHeadingGapDips = 12;
inline constexpr int kDialogButtonRowGapDips = 24;
inline constexpr int kDialogRowGapDips = 8;
inline constexpr int kDialogRowLabelGapDips = 16;
// 資料列的標籤欄最多佔內容寬度的比例，其餘給值，避免長標籤把值擠成窄欄
inline constexpr int kDialogRowLabelMaxPercent = 40;
inline constexpr int kDialogButtonHeightDips = 32;
inline constexpr int kDialogButtonMinWidthDips = 88;
inline constexpr int kDialogButtonPaddingXDips = 20;
inline constexpr int kDialogButtonSpacingDips = 8;
inline constexpr int kDialogButtonCornerDips = 8;
inline constexpr int kDialogFocusRingDips = 2;

// 設定視窗：獨立的長駐視窗，內容是一張張卡片（一個設定一張），超過視窗高度時捲動
// 「誰在操作」：沿螢幕邊緣的光暈與頂端的標章
inline constexpr int kGlowWidthDips = 36;
inline constexpr int kGlowPeakAlphaPercent = 70;
inline constexpr int kBadgeTopMarginDips = 12;
inline constexpr int kBadgeHeightDips = 36;
inline constexpr int kBadgePaddingDips = 12;
inline constexpr int kBadgeLogoDips = 22;
inline constexpr int kBadgeLogoGapDips = 8;
inline constexpr int kBadgeBorderDips = 2;
inline constexpr int kOverlayFadeInMilliseconds = 160;
inline constexpr int kOverlayFadeOutMilliseconds = 500;
inline constexpr int kOverlayFrameMilliseconds = 33;
inline constexpr int kOverlayPulsePeriodMilliseconds = 1800;
// 脈動只在這個範圍內起伏，最暗時仍清楚看得到
inline constexpr int kOverlayPulseMinPercent = 70;

inline constexpr int kSettingsWidthDips = 560;
inline constexpr int kSettingsPaddingDips = 24;
inline constexpr int kSettingsTitleHeightDips = 56;
inline constexpr int kSettingsCardPaddingDips = 16;
inline constexpr int kSettingsCardCornerDips = 12;
inline constexpr int kSettingsCardGapDips = 8;
inline constexpr int kSettingsSectionGapDips = 24;
inline constexpr int kSettingsTextGapDips = 4;
inline constexpr int kSettingsActionGapDips = 16;
inline constexpr int kSettingsCloseSizeDips = 32;
inline constexpr int kSettingsCloseGlyphDips = 16;
inline constexpr int kSettingsScrollStepDips = 48;
inline constexpr int kSettingsScrollbarWidthDips = 4;
inline constexpr int kSettingsMaxHeightPercent = 85;

// 系統訊息字型的放大倍率：螢幕中央的狀態文字要在縮小的裝置畫面上仍讀得清楚，對話框標題要比內文醒目
inline constexpr int kStatusFontScalePercent = 170;
inline constexpr int kDialogHeadingScalePercent = 135;

// Windows 11 內建的單色線條圖示字型；符號字型只用於它沒有的旋轉箭頭（沒有逆時針版）
inline constexpr wchar_t kIconFontFace[] = L"Segoe Fluent Icons";
inline constexpr wchar_t kSymbolFontFace[] = L"Segoe UI Symbol";
inline constexpr wchar_t kGlyphClose[] = L"\uE711";
inline constexpr wchar_t kGlyphMinimize[] = L"\uE738";
inline constexpr wchar_t kGlyphTopmost[] = L"\uE718";
inline constexpr wchar_t kGlyphTouch[] = L"\uE815";
inline constexpr wchar_t kGlyphRotateClockwise[] = L"\u21BB";
inline constexpr wchar_t kGlyphRotateCounterClockwise[] = L"\u21BA";
inline constexpr wchar_t kGlyphResolution[] = L"\uE9A6";
inline constexpr wchar_t kGlyphScreenshot[] = L"\uE722";
inline constexpr wchar_t kGlyphZoom[] = L"\uE8A3";
inline constexpr wchar_t kGlyphAiAgent[] = L"\uE99A";
inline constexpr wchar_t kGlyphPauseAi[] = L"\uE769";
inline constexpr wchar_t kGlyphSettings[] = L"\uE713";
inline constexpr wchar_t kGlyphCheck[] = L"\uE73E";

inline constexpr COLORREF kBezelColor = RGB(14, 14, 14);
inline constexpr COLORREF kBezelBorderColor = RGB(72, 72, 72);
inline constexpr COLORREF kScreenColor = RGB(0, 0, 0);
inline constexpr COLORREF kCameraColor = RGB(34, 38, 50);
inline constexpr COLORREF kCameraRimColor = RGB(62, 66, 80);
inline constexpr COLORREF kWindowsButtonColor = RGB(120, 120, 120);
inline constexpr COLORREF kWindowsButtonHotColor = RGB(200, 200, 200);
inline constexpr COLORREF kWindowsButtonPressedColor = RGB(255, 255, 255);

inline constexpr COLORREF kStatusTextColor = RGB(220, 220, 220);
inline constexpr COLORREF kToolbarBackgroundColor = RGB(38, 38, 38);
inline constexpr COLORREF kToolbarBorderColor = RGB(84, 84, 84);
inline constexpr COLORREF kTooltipBackgroundColor = RGB(16, 16, 16);
inline constexpr COLORREF kTooltipBorderColor = RGB(64, 64, 64);
inline constexpr COLORREF kTooltipTextColor = RGB(235, 235, 235);
inline constexpr COLORREF kGlyphColor = RGB(235, 235, 235);
inline constexpr COLORREF kButtonHoverColor = RGB(68, 68, 68);
inline constexpr COLORREF kButtonPressedColor = RGB(96, 96, 96);
inline constexpr COLORREF kDialogSecondaryColor = RGB(56, 56, 56);
inline constexpr COLORREF kDialogPrimaryColor = RGB(235, 235, 235);
inline constexpr COLORREF kDialogPrimaryHoverColor = RGB(255, 255, 255);
inline constexpr COLORREF kDialogPrimaryPressedColor = RGB(190, 190, 190);
inline constexpr COLORREF kDialogPrimaryTextColor = RGB(20, 20, 20);
inline constexpr COLORREF kDialogFocusRingColor = RGB(138, 180, 248);
inline constexpr COLORREF kUnknownClientColor = RGB(154, 160, 166);
inline constexpr COLORREF kBadgeBackgroundColor = RGB(32, 32, 32);
inline constexpr COLORREF kSettingsCardColor = RGB(48, 48, 48);
inline constexpr COLORREF kSettingsDescriptionColor = RGB(160, 160, 160);
inline constexpr COLORREF kSettingsScrollbarColor = RGB(110, 110, 110);

}  // namespace simulator
