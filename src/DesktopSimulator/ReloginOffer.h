#pragma once

#include <windows.h>

#include "Localization.h"

namespace simulator {

// 代理程式只在登入時啟動，所以安裝或更新之後，已經登入的 Child Session 要登出再連線才有（新的）代理程式。
// 這會關掉 Child Session 裡所有開著的程式，所以先問；沒有 Child Session 時下次連線自然會啟動，不必問。
// body 說明這次為什麼需要重新登入。回傳對話框是否真的顯示過（使用者選了什麼不論），
// 沒有 Child Session 時沒有東西可問，回傳 false
bool OfferRelogin(HWND owner, TextId body);

}  // namespace simulator
