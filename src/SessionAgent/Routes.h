#pragma once

#include <string>

#include "HttpMessage.h"

namespace agent {

// 認證後依路徑分派。
//   GET  /health      -> {"session":N,"width":W,"height":H}
//   GET  /screenshot  -> image/png
//   POST /click?x=&y= -> {"ok":true}
//   POST /type        -> 本文是要輸入的 UTF-8 文字
//   POST /key         -> 本文是按鍵序列，語法見 KeyboardInjector.h；?action=press|down|up、?hold_ms=
//   POST /logout      -> 登出這個工作階段（?force 強制）
//   POST /launch?file=&args=&dir= -> 在這個工作階段啟動程式或開啟檔案，回傳 {"ok":true,"pid":N}
// 未帶正確 token 一律 401，不透露路徑是否存在
HttpResponse RouteRequest(const HttpRequest& request, const std::string& token);

}  // namespace agent
