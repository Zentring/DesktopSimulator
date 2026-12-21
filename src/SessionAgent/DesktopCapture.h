#pragma once

#include <windows.h>

#include <vector>

namespace agent {

// 擷取這個工作階段的主螢幕，編成 PNG
HRESULT CaptureDesktopPng(std::vector<BYTE>& png);

// 主螢幕的像素尺寸（程式為 per-monitor DPI aware，所以不受縮放影響）
SIZE PrimaryScreenSize();

}  // namespace agent
