#include "ClientBrand.h"

#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>

#include "ErrorText.h"
#include "Theme.h"

namespace simulator {
namespace {

using Microsoft::WRL::ComPtr;

struct BrandEntry {
    std::string_view nameFragment;
    ClientBrand brand;
};

// 顏色取自各家標誌的主色，標誌資源由 ClientLogos.rc 提供（沒有該檔時整張表退回通用外觀）
constexpr std::array<BrandEntry, 3> kKnownBrands = {{
    {"claude", {RGB(217, 119, 87), L"LOGO_CLAUDE"}},
    {"codex", {RGB(100, 120, 255), L"LOGO_CODEX"}},
    {"gemini", {RGB(66, 133, 244), L"LOGO_GEMINI"}},
}};

std::string ToLowerAscii(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
    return text;
}

bool TryGetResourceBytes(const wchar_t* resourceName, const void*& data, DWORD& size) {
    const HRSRC resource = FindResourceW(nullptr, resourceName, RT_RCDATA);
    if (resource == nullptr) {
        return false;  // 沒內嵌標誌是正常情況（退路），不當作錯誤
    }
    const HGLOBAL loaded = LoadResource(nullptr, resource);
    size = SizeofResource(nullptr, resource);
    data = loaded != nullptr ? LockResource(loaded) : nullptr;
    return data != nullptr && size != 0;
}

// 把 PNG 位元組縮放並轉成預乘 BGRA；每一步失敗都回報 HRESULT
HRESULT DecodeScaledPng(const void* data, DWORD size, int edge, std::vector<BYTE>& pixels) {
    ComPtr<IWICImagingFactory> factory;
    HRESULT result = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
    ComPtr<IWICStream> stream;
    if (SUCCEEDED(result)) {
        result = factory->CreateStream(&stream);
    }
    if (SUCCEEDED(result)) {
        result = stream->InitializeFromMemory(static_cast<WICInProcPointer>(const_cast<void*>(data)), size);
    }
    ComPtr<IWICBitmapDecoder> decoder;
    if (SUCCEEDED(result)) {
        result = factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder);
    }
    ComPtr<IWICBitmapFrameDecode> frame;
    if (SUCCEEDED(result)) {
        result = decoder->GetFrame(0, &frame);
    }
    ComPtr<IWICBitmapScaler> scaler;
    if (SUCCEEDED(result)) {
        result = factory->CreateBitmapScaler(&scaler);
    }
    if (SUCCEEDED(result)) {
        result = scaler->Initialize(frame.Get(), static_cast<UINT>(edge), static_cast<UINT>(edge), WICBitmapInterpolationModeHighQualityCubic);
    }
    ComPtr<IWICFormatConverter> converter;
    if (SUCCEEDED(result)) {
        result = factory->CreateFormatConverter(&converter);
    }
    if (SUCCEEDED(result)) {
        result = converter->Initialize(scaler.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0,
                                       WICBitmapPaletteTypeCustom);
    }
    if (SUCCEEDED(result)) {
        const UINT stride = static_cast<UINT>(edge) * 4;
        pixels.resize(static_cast<std::size_t>(stride) * static_cast<std::size_t>(edge));
        result = converter->CopyPixels(nullptr, stride, static_cast<UINT>(pixels.size()), pixels.data());
    }
    return result;
}

}  // namespace

ClientBrand ResolveClientBrand(const std::string& clientName) {
    const std::string lowered = ToLowerAscii(clientName);
    for (const BrandEntry& entry : kKnownBrands) {
        if (lowered.find(entry.nameFragment) != std::string::npos) {
            return entry.brand;
        }
    }
    return ClientBrand{kUnknownClientColor, nullptr};
}

HBITMAP LoadLogoBitmap(const wchar_t* resourceName, int size) {
    const void* data = nullptr;
    DWORD dataSize = 0;
    if (resourceName == nullptr || !TryGetResourceBytes(resourceName, data, dataSize)) {
        return nullptr;
    }
    std::vector<BYTE> pixels;
    const HRESULT decoded = DecodeScaledPng(data, dataSize, size, pixels);
    if (FAILED(decoded)) {
        TraceFailure(L"DecodeScaledPng", decoded);
        return nullptr;
    }
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = size;
    info.bmiHeader.biHeight = -size;  // 由上往下
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    const HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bitmap == nullptr) {
        TraceFailure(L"CreateDIBSection(logo)", LastErrorAsHResult());
        return nullptr;
    }
    std::copy(pixels.begin(), pixels.end(), static_cast<BYTE*>(bits));
    return bitmap;
}

}  // namespace simulator
