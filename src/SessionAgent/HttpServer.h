#pragma once

#include <windows.h>

#include <functional>

#include "HttpMessage.h"

namespace agent {

using RequestHandler = std::function<HttpResponse(const HttpRequest&)>;

// 在 127.0.0.1 上接受連線，一條連線一個請求，循序處理（回應後即關閉連線）。只有無法繼續接受連線時才返回
HRESULT RunHttpServer(unsigned short port, const RequestHandler& handler);

}  // namespace agent
