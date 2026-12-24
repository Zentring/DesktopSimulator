#pragma once

#include <windows.h>

namespace simulator {

// 觸控點的圓點圖樣。單指當游標、雙指畫成兩個靶心視窗，共用同一張圖才會一致

// 逐像素透明、已預乘的點陣圖，呼叫端負責 DeleteObject。失敗回傳 nullptr
HBITMAP CreateTouchTargetBitmap(int size);

// 熱點在圓心的游標，呼叫端負責 DestroyCursor。失敗回傳 nullptr
HCURSOR CreateTouchTargetCursor(int size);

}  // namespace simulator
