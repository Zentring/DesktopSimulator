// 把工具列圖示輸出成 README 用的 PNG。直接呼叫模擬器的 IconPainter，文件與程式的圖示才不會各畫一套。
// 在倉庫根目錄的「x64 Native Tools」命令提示字元執行：
//   cl /nologo /utf-8 /std:c++20 /EHsc /DUNICODE /D_UNICODE /Isrc\DesktopSimulator tools\render-toolbar-icons.cpp src\DesktopSimulator\IconPainter.cpp gdiplus.lib user32.lib gdi32.lib ole32.lib /Fe:%TEMP%\render-icons.exe /Fo%TEMP%\
//   %TEMP%\render-icons.exe
#include <windows.h>

#include <cstdio>
#include <string>

#include "IconPainter.h"
#include "Theme.h"

namespace {

constexpr int kImageSize = 48;
constexpr int kIconSize = 36;
constexpr Gdiplus::REAL kCornerDiameter = 14;

struct IconFile {
    simulator::Icon icon;
    const wchar_t* name;
};

constexpr IconFile kIconFiles[] = {
    {simulator::Icon::Close, L"close"},
    {simulator::Icon::Minimize, L"minimize"},
    {simulator::Icon::Topmost, L"topmost"},
    {simulator::Icon::Touch, L"touch"},
    {simulator::Icon::PinchZoom, L"pinch-zoom"},
    {simulator::Icon::RotateGesture, L"rotate-gesture"},
    {simulator::Icon::RotateClockwise, L"rotate-clockwise"},
    {simulator::Icon::RotateCounterClockwise, L"rotate-counterclockwise"},
    {simulator::Icon::Resolution, L"resolution"},
    {simulator::Icon::Zoom, L"zoom"},
    {simulator::Icon::Screenshot, L"screenshot"},
    {simulator::Icon::AiAgent, L"ai-agent"},
    {simulator::Icon::PauseAi, L"pause-ai"},
};

Gdiplus::Color ToGdiplusColor(COLORREF color) {
    Gdiplus::Color converted;
    converted.SetFromCOLORREF(color);
    return converted;
}

// 圖示是淺色的，墊上工具列的深色底，在 GitHub 的淺色與深色主題都看得見
void PaintButton(Gdiplus::Graphics& graphics, simulator::Icon icon) {
    constexpr Gdiplus::REAL size = kImageSize;
    Gdiplus::GraphicsPath background;
    background.AddArc(0.0f, 0.0f, kCornerDiameter, kCornerDiameter, 180, 90);
    background.AddArc(size - kCornerDiameter, 0.0f, kCornerDiameter, kCornerDiameter, 270, 90);
    background.AddArc(size - kCornerDiameter, size - kCornerDiameter, kCornerDiameter, kCornerDiameter, 0, 90);
    background.AddArc(0.0f, size - kCornerDiameter, kCornerDiameter, kCornerDiameter, 90, 90);
    background.CloseFigure();
    const Gdiplus::SolidBrush brush(ToGdiplusColor(simulator::kToolbarBackgroundColor));
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.FillPath(&brush, &background);

    constexpr Gdiplus::REAL margin = (kImageSize - kIconSize) / 2.0f;
    simulator::DrawIcon(graphics, icon, Gdiplus::RectF(margin, margin, kIconSize, kIconSize),
                        ToGdiplusColor(simulator::kGlyphColor));
}

bool SaveIcon(const IconFile& file, const CLSID& pngEncoder) {
    Gdiplus::Bitmap bitmap(kImageSize, kImageSize, PixelFormat32bppARGB);
    Gdiplus::Graphics graphics(&bitmap);
    PaintButton(graphics, file.icon);
    const std::wstring path = std::wstring(L"docs\\images\\icons\\") + file.name + L".png";
    return bitmap.Save(path.c_str(), &pngEncoder) == Gdiplus::Ok;
}

int SaveAllIcons() {
    CLSID pngEncoder{};
    if (FAILED(CLSIDFromString(L"{557cf406-1a04-11d3-9a73-0000f81ef32e}", &pngEncoder))) {
        return 1;
    }
    for (const IconFile& file : kIconFiles) {
        if (!SaveIcon(file, pngEncoder)) {
            fwprintf(stderr, L"cannot save %ls\n", file.name);
            return 1;
        }
    }
    return 0;
}

}  // namespace

int main() {
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) {
        return 1;
    }
    const int result = SaveAllIcons();
    Gdiplus::GdiplusShutdown(token);
    return result;
}
