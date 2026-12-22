#pragma once

#include <cstddef>
#include <cstdint>
#include <format>
#include <string>

// 判斷兩份檔案內容是否相同用的指紋（FNV-1a 64 位元）。不是安全用途，只要「內容不同就幾乎一定不同」；
// 模擬器與代理程式各算一次再比對，這樣不必每次改程式都記得手動遞增版本號
inline std::string ContentFingerprint(const void* data, std::size_t size) {
    constexpr std::uint64_t kOffsetBasis = 14695981039346656037ull;
    constexpr std::uint64_t kPrime = 1099511628211ull;
    std::uint64_t hash = kOffsetBasis;
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (std::size_t index = 0; index < size; ++index) {
        hash ^= bytes[index];
        hash *= kPrime;
    }
    return std::format("{:016x}", hash);
}
