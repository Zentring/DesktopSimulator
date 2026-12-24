#include "IconPainter.h"

#include <cmath>
#include <initializer_list>
#include <iterator>
#include <numbers>
#include <vector>

#include "ErrorText.h"

namespace simulator {
namespace {

// 所有圖示都畫在 24×24 的格子裡，內容大約落在 4～20；線寬與圓角也以格子為單位，縮放後自然成比例
constexpr Gdiplus::REAL kGridSize = 24.0f;
constexpr Gdiplus::REAL kStrokeWidth = 1.6f;
constexpr Gdiplus::REAL kQuarterTurnDegrees = 90.0f;
constexpr Gdiplus::REAL kHalfTurnDegrees = 180.0f;

constexpr int kGearTeeth = 8;
constexpr Gdiplus::REAL kGearOuterRadius = 8.6f;
constexpr Gdiplus::REAL kGearRootRadius = 6.6f;
constexpr Gdiplus::REAL kGearRootHalfAngleDegrees = 13.0f;
constexpr Gdiplus::REAL kGearTipHalfAngleDegrees = 8.0f;
constexpr Gdiplus::REAL kGearHoleRadius = 2.8f;

// GDI+ 要在整個行程裡啟動一次；第一次畫圖示時才啟動，行程結束時關閉
class GdiplusSession {
public:
    GdiplusSession() {
        Gdiplus::GdiplusStartupInput input;
        if (Gdiplus::GdiplusStartup(&m_token, &input, nullptr) != Gdiplus::Ok) {
            TraceFailure(L"GdiplusStartup(icons)", E_FAIL);
            m_token = 0;
        }
    }
    ~GdiplusSession() {
        if (m_token != 0) {
            Gdiplus::GdiplusShutdown(m_token);
        }
    }
    GdiplusSession(const GdiplusSession&) = delete;
    GdiplusSession& operator=(const GdiplusSession&) = delete;

    bool Ready() const { return m_token != 0; }

private:
    ULONG_PTR m_token = 0;
};

bool EnsureGdiplus() {
    static const GdiplusSession session;
    return session.Ready();
}

// 一次畫圖示要用的筆與刷：同一個顏色，線條與填滿共用
struct Tools {
    Gdiplus::Graphics& graphics;
    Gdiplus::Pen pen;
    Gdiplus::SolidBrush brush;

    Tools(Gdiplus::Graphics& target, Gdiplus::Color color) : graphics(target), pen(color, kStrokeWidth), brush(color) {
        pen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
        pen.SetLineJoin(Gdiplus::LineJoinRound);
    }

    void Line(Gdiplus::REAL x1, Gdiplus::REAL y1, Gdiplus::REAL x2, Gdiplus::REAL y2) { graphics.DrawLine(&pen, x1, y1, x2, y2); }
    void Polyline(std::initializer_list<Gdiplus::PointF> points) {
        graphics.DrawLines(&pen, points.begin(), static_cast<INT>(points.size()));
    }
    void Ring(Gdiplus::REAL centerX, Gdiplus::REAL centerY, Gdiplus::REAL radius) {
        graphics.DrawEllipse(&pen, centerX - radius, centerY - radius, 2 * radius, 2 * radius);
    }
    void Dot(Gdiplus::REAL centerX, Gdiplus::REAL centerY, Gdiplus::REAL radius) {
        graphics.FillEllipse(&brush, centerX - radius, centerY - radius, 2 * radius, 2 * radius);
    }
};

void AddRoundedRectangle(Gdiplus::GraphicsPath& path, Gdiplus::REAL x, Gdiplus::REAL y, Gdiplus::REAL width, Gdiplus::REAL height,
                         Gdiplus::REAL radius) {
    const Gdiplus::REAL diameter = 2 * radius;
    path.AddArc(x, y, diameter, diameter, kHalfTurnDegrees, kQuarterTurnDegrees);
    path.AddArc(x + width - diameter, y, diameter, diameter, 270.0f, kQuarterTurnDegrees);
    path.AddArc(x + width - diameter, y + height - diameter, diameter, diameter, 0.0f, kQuarterTurnDegrees);
    path.AddArc(x, y + height - diameter, diameter, diameter, kQuarterTurnDegrees, kQuarterTurnDegrees);
    path.CloseFigure();
}

void StrokeRoundedRectangle(Tools& tools, Gdiplus::REAL x, Gdiplus::REAL y, Gdiplus::REAL width, Gdiplus::REAL height, Gdiplus::REAL radius) {
    Gdiplus::GraphicsPath path;
    AddRoundedRectangle(path, x, y, width, height, radius);
    tools.graphics.DrawPath(&tools.pen, &path);
}

void FillRoundedRectangle(Tools& tools, Gdiplus::REAL x, Gdiplus::REAL y, Gdiplus::REAL width, Gdiplus::REAL height, Gdiplus::REAL radius) {
    Gdiplus::GraphicsPath path;
    AddRoundedRectangle(path, x, y, width, height, radius);
    tools.graphics.FillPath(&tools.brush, &path);
}

void DrawClose(Tools& tools) {
    tools.Line(6.5f, 6.5f, 17.5f, 17.5f);
    tools.Line(17.5f, 6.5f, 6.5f, 17.5f);
}

void DrawMinimize(Tools& tools) {
    tools.Line(6.0f, 12.0f, 18.0f, 12.0f);
}

void DrawTopmost(Tools& tools) {
    const Gdiplus::PointF head[] = {{9.0f, 4.0f}, {15.0f, 4.0f}, {15.0f, 10.0f}, {17.5f, 13.5f}, {6.5f, 13.5f}, {9.0f, 10.0f}};
    tools.graphics.DrawPolygon(&tools.pen, head, static_cast<INT>(std::size(head)));
    tools.Line(12.0f, 13.5f, 12.0f, 20.0f);
}

// 觸控點：實心的點加一圈外環
void DrawTouch(Tools& tools) {
    tools.Dot(12.0f, 12.0f, 2.4f);
    tools.Ring(12.0f, 12.0f, 6.4f);
}

// 捏合：斜對角的兩個接觸點，各帶一個向外的箭頭
void DrawPinchZoom(Tools& tools) {
    tools.Dot(9.5f, 14.5f, 2.0f);
    tools.Dot(14.5f, 9.5f, 2.0f);
    tools.Line(8.0f, 16.0f, 4.5f, 19.5f);
    tools.Polyline({{4.5f, 16.0f}, {4.5f, 19.5f}, {8.0f, 19.5f}});
    tools.Line(16.0f, 8.0f, 19.5f, 4.5f);
    tools.Polyline({{16.0f, 4.5f}, {19.5f, 4.5f}, {19.5f, 8.0f}});
}

// 旋轉手勢：兩個接觸點加繞行的弧線
void DrawRotateGesture(Tools& tools) {
    tools.Dot(9.0f, 15.0f, 2.4f);
    tools.Dot(17.0f, 15.0f, 2.4f);
    tools.graphics.DrawArc(&tools.pen, 4.0f, 5.0f, 18.0f, 18.0f, 215.0f, 110.0f);
    tools.Polyline({{15.6f, 3.6f}, {18.4f, 6.4f}, {14.8f, 7.6f}});
}

// 缺一段的圓圈加箭頭，缺口在右上方；逆時針版左右鏡射
void DrawRotate(Tools& tools) {
    tools.graphics.DrawArc(&tools.pen, 5.5f, 5.5f, 13.0f, 13.0f, -30.0f, 300.0f);
    tools.Polyline({{11.2f, 3.3f}, {13.6f, 5.5f}, {11.2f, 7.7f}});
}

void DrawResolution(Tools& tools) {
    StrokeRoundedRectangle(tools, 3.5f, 6.0f, 17.0f, 12.0f, 1.8f);
    tools.Line(8.0f, 12.0f, 16.0f, 12.0f);
    tools.Polyline({{10.0f, 10.0f}, {8.0f, 12.0f}, {10.0f, 14.0f}});
    tools.Polyline({{14.0f, 10.0f}, {16.0f, 12.0f}, {14.0f, 14.0f}});
}

void DrawZoom(Tools& tools) {
    tools.Ring(10.5f, 10.5f, 5.5f);
    tools.Line(14.6f, 14.6f, 19.5f, 19.5f);
}

void DrawScreenshot(Tools& tools) {
    StrokeRoundedRectangle(tools, 4.0f, 8.0f, 16.0f, 11.0f, 2.4f);
    tools.Polyline({{8.5f, 8.0f}, {9.8f, 5.8f}, {14.2f, 5.8f}, {15.5f, 8.0f}});
    tools.Ring(12.0f, 13.5f, 3.0f);
}

void DrawAiAgent(Tools& tools) {
    StrokeRoundedRectangle(tools, 5.0f, 8.0f, 14.0f, 10.0f, 3.0f);
    tools.Line(12.0f, 8.0f, 12.0f, 5.2f);
    tools.Dot(12.0f, 4.3f, 1.1f);
    tools.Dot(9.2f, 13.0f, 1.1f);
    tools.Dot(14.8f, 13.0f, 1.1f);
    tools.Line(3.0f, 11.5f, 3.0f, 14.5f);
    tools.Line(21.0f, 11.5f, 21.0f, 14.5f);
}

void DrawPauseAi(Tools& tools) {
    FillRoundedRectangle(tools, 7.0f, 6.0f, 3.4f, 12.0f, 1.2f);
    FillRoundedRectangle(tools, 13.6f, 6.0f, 3.4f, 12.0f, 1.2f);
}

Gdiplus::PointF PolarPoint(Gdiplus::REAL radius, Gdiplus::REAL degrees) {
    const Gdiplus::REAL radians = degrees * std::numbers::pi_v<float> / kHalfTurnDegrees;
    return {12.0f + radius * std::cos(radians), 12.0f + radius * std::sin(radians)};
}

// 外緣有齒的輪廓，中間一個孔；每顆齒的根部寬、齒頂窄
void DrawSettings(Tools& tools) {
    Gdiplus::GraphicsPath outline;
    const Gdiplus::REAL toothSpan = 360.0f / kGearTeeth;
    std::vector<Gdiplus::PointF> points;
    for (int tooth = 0; tooth < kGearTeeth; ++tooth) {
        const Gdiplus::REAL center = tooth * toothSpan;
        points.push_back(PolarPoint(kGearRootRadius, center - kGearRootHalfAngleDegrees));
        points.push_back(PolarPoint(kGearOuterRadius, center - kGearTipHalfAngleDegrees));
        points.push_back(PolarPoint(kGearOuterRadius, center + kGearTipHalfAngleDegrees));
        points.push_back(PolarPoint(kGearRootRadius, center + kGearRootHalfAngleDegrees));
    }
    tools.graphics.DrawPolygon(&tools.pen, points.data(), static_cast<INT>(points.size()));
    tools.Ring(12.0f, 12.0f, kGearHoleRadius);
}

void DrawCheck(Tools& tools) {
    tools.Polyline({{6.0f, 12.5f}, {10.3f, 16.8f}, {18.0f, 8.0f}});
}

}  // namespace

void DrawIcon(Gdiplus::Graphics& graphics, Icon icon, const Gdiplus::RectF& bounds, Gdiplus::Color color) {
    const Gdiplus::REAL side = std::fmin(bounds.Width, bounds.Height);
    if (side <= 0) {
        return;
    }
    const Gdiplus::GraphicsState saved = graphics.Save();
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.TranslateTransform(bounds.X + (bounds.Width - side) / 2, bounds.Y + (bounds.Height - side) / 2);
    graphics.ScaleTransform(side / kGridSize, side / kGridSize);

    Tools tools(graphics, color);
    switch (icon) {
        case Icon::Close: DrawClose(tools); break;
        case Icon::Minimize: DrawMinimize(tools); break;
        case Icon::Topmost: DrawTopmost(tools); break;
        case Icon::Touch: DrawTouch(tools); break;
        case Icon::PinchZoom: DrawPinchZoom(tools); break;
        case Icon::RotateGesture: DrawRotateGesture(tools); break;
        case Icon::RotateClockwise: DrawRotate(tools); break;
        case Icon::RotateCounterClockwise:
            graphics.TranslateTransform(kGridSize, 0);
            graphics.ScaleTransform(-1.0f, 1.0f);
            DrawRotate(tools);
            break;
        case Icon::Resolution: DrawResolution(tools); break;
        case Icon::Zoom: DrawZoom(tools); break;
        case Icon::Screenshot: DrawScreenshot(tools); break;
        case Icon::AiAgent: DrawAiAgent(tools); break;
        case Icon::PauseAi: DrawPauseAi(tools); break;
        case Icon::Settings: DrawSettings(tools); break;
        case Icon::Check: DrawCheck(tools); break;
    }
    graphics.Restore(saved);
}

void DrawIcon(HDC deviceContext, Icon icon, const RECT& bounds, COLORREF color) {
    if (!EnsureGdiplus()) {
        return;
    }
    Gdiplus::Graphics graphics(deviceContext);
    const Gdiplus::RectF area(static_cast<Gdiplus::REAL>(bounds.left), static_cast<Gdiplus::REAL>(bounds.top),
                              static_cast<Gdiplus::REAL>(bounds.right - bounds.left), static_cast<Gdiplus::REAL>(bounds.bottom - bounds.top));
    DrawIcon(graphics, icon, area, Gdiplus::Color(255, GetRValue(color), GetGValue(color), GetBValue(color)));
}

}  // namespace simulator
