#include "DeviceSkin.h"

#include "AppConstants.h"
#include "Dpi.h"
#include "Theme.h"

namespace simulator {
namespace {

// 順序即裝置順時針旋轉時 Windows 實體鍵經過的邊
enum class Edge { Bottom, Left, Top, Right };
constexpr int kEdgeCount = 4;
constexpr int kOppositeEdgeOffset = 2;
constexpr int kLogoTileCount = 2;

Edge EdgeAfterQuarterTurns(int quarterTurns) {
    return static_cast<Edge>(quarterTurns % kEdgeCount);
}

int QuarterTurnsOf(Orientation orientation) {
    return static_cast<int>(orientation) / kRotationStepDegrees;
}

// Windows 實體鍵所在的邊較厚，其餘三邊等寬
int EdgeThickness(Edge edge, Edge buttonEdge, UINT dpi) {
    return ScaleDips(edge == buttonEdge ? kWindowsButtonEdgeThicknessDips : kBezelThicknessDips, dpi);
}

Edge ButtonEdgeOf(Orientation orientation) {
    return EdgeAfterQuarterTurns(QuarterTurnsOf(orientation));
}

// 邊上的長條（命中範圍）：沿著邊 length、垂直於邊為外框厚度，置中
RECT EdgeSlot(const RECT& client, int thickness, Edge edge, int length) {
    const int centerX = (client.left + client.right) / 2;
    const int centerY = (client.top + client.bottom) / 2;
    switch (edge) {
        case Edge::Bottom:
            return RECT{centerX - length / 2, client.bottom - thickness, centerX + length / 2, client.bottom};
        case Edge::Top:
            return RECT{centerX - length / 2, client.top, centerX + length / 2, client.top + thickness};
        case Edge::Left:
            return RECT{client.left, centerY - length / 2, client.left + thickness, centerY + length / 2};
        case Edge::Right:
            return RECT{client.right - thickness, centerY - length / 2, client.right, centerY + length / 2};
    }
    return RECT{};
}

POINT CenterOf(const RECT& bounds) {
    return POINT{(bounds.left + bounds.right) / 2, (bounds.top + bounds.bottom) / 2};
}

RECT SquareAround(POINT center, int diameter) {
    return RECT{center.x - diameter / 2, center.y - diameter / 2, center.x + diameter / 2 + diameter % 2,
                center.y + diameter / 2 + diameter % 2};
}

COLORREF ColorOf(const WindowsButtonState& state) {
    if (state.pressed) {
        return kWindowsButtonPressedColor;
    }
    return state.hot ? kWindowsButtonHotColor : kWindowsButtonColor;
}

void PaintCamera(HDC deviceContext, const RECT& camera) {
    const HBRUSH lens = CreateSolidBrush(kCameraColor);
    const HPEN rim = CreatePen(PS_SOLID, 1, kCameraRimColor);
    const HGDIOBJ previousBrush = SelectObject(deviceContext, lens);
    const HGDIOBJ previousPen = SelectObject(deviceContext, rim);
    Ellipse(deviceContext, camera.left, camera.top, camera.right, camera.bottom);
    SelectObject(deviceContext, previousPen);
    SelectObject(deviceContext, previousBrush);
    DeleteObject(rim);
    DeleteObject(lens);
}

void PaintWindowsLogo(HDC deviceContext, const RECT& button, UINT dpi, COLORREF color) {
    const int logoSize = ScaleDips(kWindowsLogoSizeDips, dpi);
    const int gap = ScaleDips(kWindowsLogoGapDips, dpi);
    const int tileSize = (logoSize - gap) / kLogoTileCount;
    const int logoExtent = tileSize * kLogoTileCount + gap;
    const POINT center = CenterOf(button);
    const int originX = center.x - logoExtent / 2;
    const int originY = center.y - logoExtent / 2;

    const HBRUSH tileBrush = CreateSolidBrush(color);
    for (int row = 0; row < kLogoTileCount; ++row) {
        for (int column = 0; column < kLogoTileCount; ++column) {
            const int tileLeft = originX + column * (tileSize + gap);
            const int tileTop = originY + row * (tileSize + gap);
            const RECT tile{tileLeft, tileTop, tileLeft + tileSize, tileTop + tileSize};
            FillRect(deviceContext, &tile, tileBrush);
        }
    }
    DeleteObject(tileBrush);
}

}  // namespace

SIZE SkinChromeSize(UINT dpi, Orientation orientation) {
    const Edge buttonEdge = ButtonEdgeOf(orientation);
    return SIZE{EdgeThickness(Edge::Left, buttonEdge, dpi) + EdgeThickness(Edge::Right, buttonEdge, dpi),
                EdgeThickness(Edge::Top, buttonEdge, dpi) + EdgeThickness(Edge::Bottom, buttonEdge, dpi)};
}

SkinLayout ComputeSkinLayout(const RECT& client, UINT dpi, Orientation orientation) {
    const Edge buttonEdge = ButtonEdgeOf(orientation);
    const Edge cameraEdge = EdgeAfterQuarterTurns(static_cast<int>(buttonEdge) + kOppositeEdgeOffset);
    const int regularThickness = ScaleDips(kBezelThicknessDips, dpi);

    SkinLayout layout{};
    layout.screen = RECT{client.left + EdgeThickness(Edge::Left, buttonEdge, dpi),
                         client.top + EdgeThickness(Edge::Top, buttonEdge, dpi),
                         client.right - EdgeThickness(Edge::Right, buttonEdge, dpi),
                         client.bottom - EdgeThickness(Edge::Bottom, buttonEdge, dpi)};
    layout.windowsButton = EdgeSlot(client, EdgeThickness(buttonEdge, buttonEdge, dpi), buttonEdge,
                                    ScaleDips(kWindowsButtonLengthDips, dpi));
    layout.camera = SquareAround(CenterOf(EdgeSlot(client, regularThickness, cameraEdge, regularThickness)),
                                 ScaleDips(kCameraDiameterDips, dpi));
    return layout;
}

void PaintSkin(HDC deviceContext, const RECT& client, const SkinLayout& layout, UINT dpi,
               const WindowsButtonState& buttonState) {
    const int corner = ScaleDips(kBezelCornerDiameterDips, dpi);
    const HBRUSH bezelBrush = CreateSolidBrush(kBezelColor);
    const HPEN borderPen = CreatePen(PS_SOLID, 1, kBezelBorderColor);
    const HGDIOBJ previousBrush = SelectObject(deviceContext, bezelBrush);
    const HGDIOBJ previousPen = SelectObject(deviceContext, borderPen);
    RoundRect(deviceContext, client.left, client.top, client.right, client.bottom, corner, corner);
    SelectObject(deviceContext, previousPen);
    SelectObject(deviceContext, previousBrush);
    DeleteObject(borderPen);
    DeleteObject(bezelBrush);

    const HBRUSH screenBrush = CreateSolidBrush(kScreenColor);
    FillRect(deviceContext, &layout.screen, screenBrush);
    DeleteObject(screenBrush);

    PaintCamera(deviceContext, layout.camera);
    PaintWindowsLogo(deviceContext, layout.windowsButton, dpi, ColorOf(buttonState));
}

HRGN CreateSkinRegion(const RECT& client, UINT dpi) {
    const int corner = ScaleDips(kBezelCornerDiameterDips, dpi);
    // 區域不含右下邊界，多一像素才不會切掉外框線
    return CreateRoundRectRgn(client.left, client.top, client.right + 1, client.bottom + 1, corner, corner);
}

}  // namespace simulator
