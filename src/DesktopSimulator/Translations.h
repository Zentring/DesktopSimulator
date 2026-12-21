#pragma once

#include <array>

#include "Localization.h"

namespace simulator {

using TextTable = std::array<const wchar_t*, kTextCount>;

const TextTable& TextTableFor(Language language);

}  // namespace simulator
