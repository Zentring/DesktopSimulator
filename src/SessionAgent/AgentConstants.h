#pragma once

#include <windows.h>

#include <cstddef>

namespace agent {

inline constexpr int kListenBacklog = 4;

// 請求都很小；超過就是亂送的資料。上限同時保護記憶體，避免被一個大請求拖垮
inline constexpr std::size_t kMaxHeaderBytes = 8192;
inline constexpr std::size_t kMaxBodyBytes = 65536;

// 伺服器一次只處理一條連線，所以慢速或卡住的客戶端必須有逾時，否則整個代理程式就被占住
inline constexpr int kSocketTimeoutMilliseconds = 5000;

// 收到結束要求後，等這麼久再結束行程，讓回應先送回去
inline constexpr DWORD kStopDelayMilliseconds = 200;

// 序列中兩步之間的間隔，讓應用程式有時間處理前一步（例如 Ctrl+A 之後的 Ctrl+C）
inline constexpr DWORD kStepDelayMilliseconds = 30;
// 按住時間的上限：伺服器一次只處理一條連線，不能讓一個請求占住太久
inline constexpr DWORD kMaxHoldMilliseconds = 5000;

// 單一請求的操作量上限，理由同按住時間：伺服器一次只處理一條連線
inline constexpr int kMaxClickCount = 3;
inline constexpr int kMaxScrollNotches = 100;
// 拖曳分成這麼多段移動，每段之間留一點時間讓目標程式處理
inline constexpr int kDragSteps = 12;
inline constexpr DWORD kDragStepDelayMilliseconds = 15;

// 控制項大綱的上限：複雜的程式（瀏覽器）元素可達數萬個，回應要能放進 AI 的脈絡，也不能讓單一請求跑太久
inline constexpr int kMaxTreeNodes = 1500;
inline constexpr int kMaxTreeDepth = 30;
inline constexpr int kDefaultForegroundTreeDepth = 12;
inline constexpr int kDefaultDesktopTreeDepth = 2;
inline constexpr std::size_t kMaxTreeTextChars = 100;

inline constexpr int kExitSuccess = 0;
inline constexpr int kExitFailure = 1;

// SendInput 的絕對座標是 0 到 65535 的正規化值
inline constexpr int kAbsoluteCoordinateRange = 65535;

inline constexpr std::size_t kTokenByteCount = 32;

}  // namespace agent
