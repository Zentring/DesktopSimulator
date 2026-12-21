#include "DesktopCapture.h"

#include <wincodec.h>
#include <wrl/client.h>

#include <memory>
#include <type_traits>

#include "ErrorText.h"

namespace agent {
namespace {

using Microsoft::WRL::ComPtr;
using simulator::Traced;

template <typename Handle, typename Deleter>
using ScopedGdi = std::unique_ptr<std::remove_pointer_t<Handle>, Deleter>;

struct ReleaseScreenContext {
    void operator()(HDC deviceContext) const { ReleaseDC(nullptr, deviceContext); }
};

struct DeleteMemoryContext {
    void operator()(HDC deviceContext) const { DeleteDC(deviceContext); }
};

struct DeleteBitmap {
    void operator()(HBITMAP bitmap) const { DeleteObject(bitmap); }
};

HRESULT CopyScreenToBitmap(SIZE size, ScopedGdi<HBITMAP, DeleteBitmap>& bitmap) {
    const ScopedGdi<HDC, ReleaseScreenContext> screen(GetDC(nullptr));
    if (!screen) {
        return Traced(simulator::LastErrorAsHResult(), L"GetDC(screen)");
    }
    const ScopedGdi<HDC, DeleteMemoryContext> memory(CreateCompatibleDC(screen.get()));
    bitmap.reset(CreateCompatibleBitmap(screen.get(), size.cx, size.cy));
    if (!memory || !bitmap) {
        return Traced(simulator::LastErrorAsHResult(), L"CreateCompatibleBitmap");
    }

    const HGDIOBJ previous = SelectObject(memory.get(), bitmap.get());
    // CAPTUREBLT 才會一併取到分層視窗（例如提示、半透明的系統介面）
    const BOOL copied = BitBlt(memory.get(), 0, 0, size.cx, size.cy, screen.get(), 0, 0, SRCCOPY | CAPTUREBLT);
    SelectObject(memory.get(), previous);
    return copied ? S_OK : Traced(simulator::LastErrorAsHResult(), L"BitBlt(screen)");
}

HRESULT EncodePng(HBITMAP bitmap, ComPtr<IStream>& stream) {
    ComPtr<IWICImagingFactory> factory;
    HRESULT result = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
    if (FAILED(result)) {
        return Traced(result, L"CoCreateInstance(WICImagingFactory)");
    }
    ComPtr<IWICBitmap> source;
    result = factory->CreateBitmapFromHBITMAP(bitmap, nullptr, WICBitmapIgnoreAlpha, &source);
    if (FAILED(result)) {
        return Traced(result, L"CreateBitmapFromHBITMAP");
    }
    result = CreateStreamOnHGlobal(nullptr, TRUE, &stream);
    if (FAILED(result)) {
        return Traced(result, L"CreateStreamOnHGlobal");
    }

    ComPtr<IWICBitmapEncoder> encoder;
    result = factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder);
    if (SUCCEEDED(result)) {
        result = encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache);
    }
    ComPtr<IWICBitmapFrameEncode> frame;
    if (SUCCEEDED(result)) {
        result = encoder->CreateNewFrame(&frame, nullptr);
    }
    if (SUCCEEDED(result)) {
        result = frame->Initialize(nullptr);
    }
    if (SUCCEEDED(result)) {
        result = frame->WriteSource(source.Get(), nullptr);
    }
    if (SUCCEEDED(result)) {
        result = frame->Commit();
    }
    if (SUCCEEDED(result)) {
        result = encoder->Commit();
    }
    return Traced(result, L"encode PNG");
}

HRESULT ReadWholeStream(IStream& stream, std::vector<BYTE>& bytes) {
    STATSTG statistics{};
    HRESULT result = stream.Stat(&statistics, STATFLAG_NONAME);
    if (FAILED(result)) {
        return Traced(result, L"IStream::Stat");
    }
    const LARGE_INTEGER start{};
    result = stream.Seek(start, STREAM_SEEK_SET, nullptr);
    if (FAILED(result)) {
        return Traced(result, L"IStream::Seek");
    }
    bytes.resize(static_cast<std::size_t>(statistics.cbSize.QuadPart));
    ULONG bytesRead = 0;
    result = stream.Read(bytes.data(), static_cast<ULONG>(bytes.size()), &bytesRead);
    if (FAILED(result) || bytesRead != bytes.size()) {
        return Traced(FAILED(result) ? result : E_FAIL, L"IStream::Read");
    }
    return S_OK;
}

}  // namespace

SIZE PrimaryScreenSize() {
    return SIZE{GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
}

HRESULT CaptureDesktopPng(std::vector<BYTE>& png) {
    ScopedGdi<HBITMAP, DeleteBitmap> bitmap;
    HRESULT result = CopyScreenToBitmap(PrimaryScreenSize(), bitmap);
    if (FAILED(result)) {
        return result;
    }
    ComPtr<IStream> stream;
    result = EncodePng(bitmap.get(), stream);
    if (FAILED(result)) {
        return result;
    }
    return ReadWholeStream(*stream.Get(), png);
}

}  // namespace agent
