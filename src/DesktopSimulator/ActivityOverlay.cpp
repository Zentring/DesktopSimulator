#include "ActivityOverlay.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <objidl.h>
#include <ole2.h>
#include <propidl.h>

#include <gdiplus.h>

#include "AppConstants.h"
#include "DrawHelpers.h"
#include "Dpi.h"
#include "ErrorText.h"
#include "Localization.h"
#include "Theme.h"
#include "UiFont.h"

#pragma comment(lib, "gdiplus.lib")

namespace simulator {
namespace {

constexpr DWORD kOverlayExStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
constexpr UINT_PTR kFrameTimerId = 1;
constexpr double kPi = 3.14159265358979323846;
constexpr BYTE kOpaque = 255;

std::wstring ToWide(const std::string& utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), length);
    return wide;
}

BYTE Premultiply(BYTE channel, int alpha) {
    return static_cast<BYTE>(channel * alpha / kOpaque);
}

// 離邊緣越遠越透明，平方衰減讓光暈外緣柔和、貼邊處最亮
int GlowAlphaAt(int distanceToEdge, int glowWidth) {
    if (distanceToEdge >= glowWidth) {
        return 0;
    }
    const double remaining = 1.0 - static_cast<double>(distanceToEdge) / glowWidth;
    return static_cast<int>(kOpaque * kGlowPeakAlphaPercent / 100.0 * remaining * remaining);
}

HBITMAP CreateGlowBitmap(int width, int height, int glowWidth, COLORREF color) {
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    const HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bitmap == nullptr) {
        TraceFailure(L"CreateDIBSection(glow)", LastErrorAsHResult());
        return nullptr;
    }
    auto* pixels = static_cast<DWORD*>(bits);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int distance = std::min({x, y, width - 1 - x, height - 1 - y});
            const int alpha = GlowAlphaAt(distance, glowWidth);
            pixels[y * width + x] = (static_cast<DWORD>(alpha) << 24) | (static_cast<DWORD>(Premultiply(GetRValue(color), alpha)) << 16) |
                                    (static_cast<DWORD>(Premultiply(GetGValue(color), alpha)) << 8) | Premultiply(GetBValue(color), alpha);
        }
    }
    return bitmap;
}

template <typename Handle>
void ReleaseGdiObject(Handle& handle) {
    if (handle != nullptr) {
        DeleteObject(handle);
        handle = nullptr;
    }
}

}  // namespace

ActivityOverlay::~ActivityOverlay() {
    for (const HWND window : {m_window, m_badge}) {
        if (window != nullptr) {
            DestroyWindow(window);
        }
    }
    ReleaseGdiObject(m_logo);
    ReleaseGdiObject(m_glowBitmap);
    ReleaseGdiObject(m_badgeBitmap);
    ReleaseGdiObject(m_font);
    if (m_gdiplusToken != 0) {
        Gdiplus::GdiplusShutdown(m_gdiplusToken);
    }
}

bool ActivityOverlay::RegisterWindowClasses(HINSTANCE instance) {
    WNDCLASSEXW glowClass{};
    glowClass.cbSize = sizeof(glowClass);
    glowClass.lpfnWndProc = &ForwardWindowMessage<ActivityOverlay>;
    glowClass.hInstance = instance;
    glowClass.lpszClassName = kActivityGlowClassName;
    WNDCLASSEXW badgeClass = glowClass;
    badgeClass.lpfnWndProc = &ActivityOverlay::BadgeWindowProc;
    badgeClass.lpszClassName = kActivityBadgeClassName;
    const auto registered = [](const WNDCLASSEXW& windowClass) {
        return RegisterClassExW(&windowClass) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
    };
    return registered(glowClass) && registered(badgeClass);
}

HRESULT ActivityOverlay::Create(HINSTANCE instance, HWND owner) {
    if (!RegisterWindowClasses(instance)) {
        return Traced(LastErrorAsHResult(), L"RegisterClassEx(activity overlay)");
    }
    Gdiplus::GdiplusStartupInput startupInput;
    if (Gdiplus::GdiplusStartup(&m_gdiplusToken, &startupInput, nullptr) != Gdiplus::Ok) {
        m_gdiplusToken = 0;
        return Traced(E_FAIL, L"GdiplusStartup");
    }
    m_owner = owner;
    m_window = CreateWindowExW(kOverlayExStyle, kActivityGlowClassName, L"", WS_POPUP, 0, 0, 1, 1, owner, nullptr, instance, this);
    if (m_window == nullptr) {
        return Traced(LastErrorAsHResult(), L"CreateWindowEx(activity glow)");
    }
    m_badge = CreateWindowExW(kOverlayExStyle, kActivityBadgeClassName, L"", WS_POPUP, 0, 0, 1, 1, owner, nullptr, instance, this);
    if (m_badge == nullptr) {
        return Traced(LastErrorAsHResult(), L"CreateWindowEx(activity badge)");
    }
    return S_OK;
}

void ActivityOverlay::Place(const RECT& screenBounds, UINT dpi) {
    const bool resized = dpi != m_dpi || (screenBounds.right - screenBounds.left) != (m_bounds.right - m_bounds.left) ||
                         (screenBounds.bottom - screenBounds.top) != (m_bounds.bottom - m_bounds.top);
    m_bounds = screenBounds;
    m_dpi = dpi;
    if (m_window == nullptr) {
        return;
    }
    if (resized && m_wanted) {
        RebuildBadge();
        RebuildGlowBitmap();
    } else if (resized) {
        ReleaseGdiObject(m_glowBitmap);
    }
    RefreshLayout();
}

void ActivityOverlay::Show(const std::string& clientName) {
    if (m_window == nullptr) {
        return;
    }
    const std::wstring name = ToWide(clientName);
    const bool changed = name != m_name || !m_wanted;
    m_name = name;
    m_wanted = true;
    if (changed) {
        m_brand = ResolveClientBrand(clientName);
        RebuildBadge();
        RebuildGlowBitmap();
        RefreshLayout();
    }
    ShowWindow(m_window, SW_SHOWNOACTIVATE);
    ShowWindow(m_badge, SW_SHOWNOACTIVATE);
    if (!m_timerRunning) {
        m_lastFrame = GetTickCount64();
        m_timerRunning = SetTimer(m_window, kFrameTimerId, kOverlayFrameMilliseconds, nullptr) != 0;
        if (!m_timerRunning) {
            TraceFailure(L"SetTimer(activity overlay)", LastErrorAsHResult());
            m_fade = 1.0;  // 沒有動畫就直接顯示，至少資訊在
            ApplyOpacity();
        }
    }
}

void ActivityOverlay::Hide() {
    m_wanted = false;
    if (m_timerRunning || m_fade == 0.0) {
        return;  // 已在淡出，或本來就沒顯示
    }
    ShowWindow(m_window, SW_HIDE);
    ShowWindow(m_badge, SW_HIDE);
    m_fade = 0.0;
}

int ActivityOverlay::CurrentAlpha() const {
    return static_cast<int>(m_fade * kOpaque);
}

// 光暈會慢慢脈動，標章保持穩定，免得文字一直閃
void ActivityOverlay::ApplyOpacity() {
    const double phase = std::sin(2.0 * kPi * static_cast<double>(GetTickCount64() % kOverlayPulsePeriodMilliseconds) / kOverlayPulsePeriodMilliseconds);
    const double pulse = (kOverlayPulseMinPercent + (100 - kOverlayPulseMinPercent) * (phase + 1.0) / 2.0) / 100.0;

    if (m_glowBitmap != nullptr) {
        const HDC screen = GetDC(nullptr);
        const HDC memory = CreateCompatibleDC(screen);
        const HGDIOBJ previous = SelectObject(memory, m_glowBitmap);
        POINT origin{m_bounds.left, m_bounds.top};
        SIZE size{m_bounds.right - m_bounds.left, m_bounds.bottom - m_bounds.top};
        POINT source{0, 0};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, static_cast<BYTE>(CurrentAlpha() * pulse), AC_SRC_ALPHA};
        if (!UpdateLayeredWindow(m_window, screen, &origin, &size, memory, &source, 0, &blend, ULW_ALPHA)) {
            TraceFailure(L"UpdateLayeredWindow(glow)", LastErrorAsHResult());
        }
        SelectObject(memory, previous);
        DeleteDC(memory);
        ReleaseDC(nullptr, screen);
    }
    UpdateBadgeWindow();
}

void ActivityOverlay::UpdateBadgeWindow() {
    if (m_badgeBitmap == nullptr) {
        return;
    }
    const int width = m_bounds.right - m_bounds.left;
    POINT origin{m_bounds.left + (width - m_badgeSize.cx) / 2, m_bounds.top + ScaleDips(kBadgeTopMarginDips, m_dpi)};
    const HDC screen = GetDC(nullptr);
    const HDC memory = CreateCompatibleDC(screen);
    const HGDIOBJ previous = SelectObject(memory, m_badgeBitmap);
    POINT source{0, 0};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, static_cast<BYTE>(CurrentAlpha()), AC_SRC_ALPHA};
    if (!UpdateLayeredWindow(m_badge, screen, &origin, &m_badgeSize, memory, &source, 0, &blend, ULW_ALPHA)) {
        TraceFailure(L"UpdateLayeredWindow(badge)", LastErrorAsHResult());
    }
    SelectObject(memory, previous);
    DeleteDC(memory);
    ReleaseDC(nullptr, screen);
}

void ActivityOverlay::OnTimer() {
    const ULONGLONG now = GetTickCount64();
    const double elapsed = static_cast<double>(now - m_lastFrame);
    m_lastFrame = now;
    const double step = elapsed / (m_wanted ? kOverlayFadeInMilliseconds : kOverlayFadeOutMilliseconds);
    m_fade = std::clamp(m_fade + (m_wanted ? step : -step), 0.0, 1.0);
    ApplyOpacity();
    if (!m_wanted && m_fade == 0.0) {
        KillTimer(m_window, kFrameTimerId);
        m_timerRunning = false;
        ShowWindow(m_window, SW_HIDE);
        ShowWindow(m_badge, SW_HIDE);
    }
}

void ActivityOverlay::RebuildGlowBitmap() {
    ReleaseGdiObject(m_glowBitmap);
    const int width = m_bounds.right - m_bounds.left;
    const int height = m_bounds.bottom - m_bounds.top;
    if (width <= 0 || height <= 0) {
        return;
    }
    m_glowBitmap = CreateGlowBitmap(width, height, ScaleDips(kGlowWidthDips, m_dpi), m_brand.color);
}

namespace {

// 兩端半圓的膠囊形
void AddPill(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& bounds) {
    const Gdiplus::REAL diameter = bounds.Height;
    path.AddArc(bounds.X, bounds.Y, diameter, diameter, 90, 180);
    path.AddArc(bounds.X + bounds.Width - diameter, bounds.Y, diameter, diameter, 270, 180);
    path.CloseFigure();
}

Gdiplus::Color ToGdiplusColor(COLORREF color) {
    return Gdiplus::Color(GetRValue(color), GetGValue(color), GetBValue(color));
}

HBITMAP CreatePremultipliedBitmap(int width, int height, void*& bits) {
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    return CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
}

}  // namespace

// 標章整張用 GDI+ 畫在逐像素透明的點陣圖上：圓角、文字與標誌都有反鋸齒，
// 用視窗區域裁切或 GDI 繪圖邊緣會有鋸齒
void ActivityOverlay::RebuildBadge() {
    ReleaseGdiObject(m_font);
    ReleaseGdiObject(m_logo);
    ReleaseGdiObject(m_badgeBitmap);
    m_font = CreateMessageFont(m_dpi, 100, FW_SEMIBOLD);
    const int logoSize = ScaleDips(kBadgeLogoDips, m_dpi);
    m_logo = LoadLogoBitmap(m_brand.logoResource, logoSize);

    LOGFONTW description{};
    if (m_font == nullptr || GetObjectW(m_font, sizeof(description), &description) == 0) {
        GetObjectW(GetStockObject(DEFAULT_GUI_FONT), sizeof(description), &description);
    }
    const HDC screen = GetDC(nullptr);
    const Gdiplus::Font textFont(screen, &description);
    ReleaseDC(nullptr, screen);

    const std::wstring text = FormatText(TextId::OverlayActingFormat, m_name);
    Gdiplus::StringFormat format(Gdiplus::StringFormat::GenericTypographic());
    format.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap | Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
    format.SetLineAlignment(Gdiplus::StringAlignmentCenter);

    Gdiplus::Bitmap measureBitmap(1, 1, PixelFormat32bppPARGB);
    Gdiplus::Graphics measureGraphics(&measureBitmap);
    Gdiplus::RectF textBox;
    measureGraphics.MeasureString(text.c_str(), static_cast<INT>(text.size()), &textFont, Gdiplus::PointF(0, 0), &format, &textBox);

    const int padding = ScaleDips(kBadgePaddingDips, m_dpi);
    const int border = ScaleDips(kBadgeBorderDips, m_dpi);
    const int gap = ScaleDips(kBadgeLogoGapDips, m_dpi);
    const int width = border + padding + logoSize + gap + static_cast<int>(std::ceil(textBox.Width)) + padding + border;
    const int height = ScaleDips(kBadgeHeightDips, m_dpi);

    void* bits = nullptr;
    m_badgeBitmap = CreatePremultipliedBitmap(width, height, bits);
    if (m_badgeBitmap == nullptr) {
        TraceFailure(L"CreateDIBSection(badge)", LastErrorAsHResult());
        return;
    }
    m_badgeSize = SIZE{width, height};

    Gdiplus::Bitmap canvas(width, height, width * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(bits));
    Gdiplus::Graphics graphics(&canvas);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
    graphics.Clear(Gdiplus::Color(0, 0, 0, 0));

    // 外圈是品牌色、內圈是深色底，標章在任何桌面背景上都清楚
    Gdiplus::GraphicsPath outer;
    AddPill(outer, Gdiplus::RectF(0, 0, static_cast<Gdiplus::REAL>(width), static_cast<Gdiplus::REAL>(height)));
    const Gdiplus::SolidBrush brandBrush(ToGdiplusColor(m_brand.color));
    graphics.FillPath(&brandBrush, &outer);
    Gdiplus::GraphicsPath inner;
    AddPill(inner, Gdiplus::RectF(static_cast<Gdiplus::REAL>(border), static_cast<Gdiplus::REAL>(border),
                                  static_cast<Gdiplus::REAL>(width - 2 * border), static_cast<Gdiplus::REAL>(height - 2 * border)));
    const Gdiplus::SolidBrush backgroundBrush(ToGdiplusColor(kBadgeBackgroundColor));
    graphics.FillPath(&backgroundBrush, &inner);

    const int logoLeft = border + padding;
    const Gdiplus::REAL logoTop = static_cast<Gdiplus::REAL>(height - logoSize) / 2;
    DrawBadgeLogo(graphics, logoLeft, logoTop, logoSize);

    Gdiplus::RectF textBounds(static_cast<Gdiplus::REAL>(logoLeft + logoSize + gap), 0, textBox.Width + 1, static_cast<Gdiplus::REAL>(height));
    const Gdiplus::SolidBrush textBrush(ToGdiplusColor(kGlyphColor));
    graphics.DrawString(text.c_str(), static_cast<INT>(text.size()), &textFont, textBounds, &format, &textBrush);
}

// 有內嵌標誌就畫標誌；沒有就畫通用的機器人圖示，顏色同品牌色
void ActivityOverlay::DrawBadgeLogo(Gdiplus::Graphics& graphics, int left, Gdiplus::REAL top, int size) {
    if (m_logo != nullptr) {
        BITMAP logoInfo{};
        if (GetObjectW(m_logo, sizeof(logoInfo), &logoInfo) != 0 && logoInfo.bmBits != nullptr) {
            Gdiplus::Bitmap logo(size, size, logoInfo.bmWidthBytes, PixelFormat32bppPARGB, static_cast<BYTE*>(logoInfo.bmBits));
            graphics.DrawImage(&logo, Gdiplus::RectF(static_cast<Gdiplus::REAL>(left), top, static_cast<Gdiplus::REAL>(size),
                                                     static_cast<Gdiplus::REAL>(size)));
            return;
        }
    }
    const Gdiplus::FontFamily family(kIconFontFace);
    const Gdiplus::Font glyphFont(&family, static_cast<Gdiplus::REAL>(size), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    const Gdiplus::SolidBrush glyphBrush(ToGdiplusColor(m_brand.color));
    Gdiplus::StringFormat centered;
    centered.SetAlignment(Gdiplus::StringAlignmentCenter);
    centered.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    graphics.DrawString(kGlyphAiAgent, -1, &glyphFont,
                        Gdiplus::RectF(static_cast<Gdiplus::REAL>(left), top, static_cast<Gdiplus::REAL>(size), static_cast<Gdiplus::REAL>(size)),
                        &centered, &glyphBrush);
}

void ActivityOverlay::RefreshLayout() {
    SetWindowPos(m_window, nullptr, m_bounds.left, m_bounds.top, m_bounds.right - m_bounds.left, m_bounds.bottom - m_bounds.top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
}

LRESULT ActivityOverlay::HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_TIMER && wParam == kFrameTimerId) {
        OnTimer();
        return 0;
    }
    if (message == WM_NCHITTEST) {
        return HTTRANSPARENT;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

// 標章視窗只負責被畫出來，不處理任何輸入
LRESULT CALLBACK ActivityOverlay::BadgeWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCHITTEST) {
        return HTTRANSPARENT;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

}  // namespace simulator
