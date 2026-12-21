#pragma once

#include <windows.h>

namespace simulator {

inline int ScaleDips(int dips, UINT dpi) {
    return MulDiv(dips, static_cast<int>(dpi), USER_DEFAULT_SCREEN_DPI);
}

}  // namespace simulator
