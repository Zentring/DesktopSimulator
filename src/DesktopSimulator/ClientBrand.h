#pragma once

#include <windows.h>

#include <string>
#include <vector>

namespace simulator {

// 某個 AI 用戶端在畫面上的呈現：光暈與標章的顏色，以及（若有內嵌）標誌的資源名稱。
// 名稱本身一律用用戶端自報的原文，不改寫，免得顯示成它不是的東西
struct ClientBrand {
    COLORREF color = 0;
    // 內嵌標誌的資源名稱；沒有內嵌或未知的用戶端為 nullptr，改畫通用圖示
    const wchar_t* logoResource = nullptr;
};

// 依用戶端自報的名稱（不分大小寫，包含即符合）找出呈現方式；認不得的用通用外觀
ClientBrand ResolveClientBrand(const std::string& clientName);

// 把內嵌的標誌解成 size×size 的預乘 alpha 32 位元點陣圖；資源不存在或解碼失敗時回傳 nullptr。
// 呼叫端負責 DeleteObject
HBITMAP LoadLogoBitmap(const wchar_t* resourceName, int size);

}  // namespace simulator
