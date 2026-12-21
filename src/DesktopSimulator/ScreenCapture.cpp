#include "ScreenCapture.h"

#include <atlbase.h>
#include <shlobj.h>
#include <wincodec.h>

#include <format>
#include <memory>
#include <string>
#include <type_traits>

#include "AppConstants.h"
#include "ErrorText.h"
#include "Localization.h"

namespace simulator {
namespace {

constexpr WORD kBitsPerPixel = 24;  // 不帶透明度，PNG 不會出現全透明

// PrintWindow 旗標，舊版 SDK 標頭可能沒有定義
constexpr UINT kPrintClientOnly = 0x1;
constexpr UINT kPrintRenderFullContent = 0x2;

struct DeviceContextDeleter {
    void operator()(HDC deviceContext) const { DeleteDC(deviceContext); }
};
using ScopedMemoryDc = std::unique_ptr<std::remove_pointer_t<HDC>, DeviceContextDeleter>;

struct GdiObjectDeleter {
    void operator()(HGDIOBJ object) const { DeleteObject(object); }
};
using ScopedBitmap = std::unique_ptr<std::remove_pointer_t<HBITMAP>, GdiObjectDeleter>;

struct CoTaskMemDeleter {
    void operator()(wchar_t* memory) const { CoTaskMemFree(memory); }
};
using ScopedShellString = std::unique_ptr<wchar_t, CoTaskMemDeleter>;

class ScopedWindowDc {
public:
    explicit ScopedWindowDc(HWND window) : m_window(window), m_deviceContext(GetDC(window)) {}
    ~ScopedWindowDc() {
        if (m_deviceContext != nullptr) {
            ReleaseDC(m_window, m_deviceContext);
        }
    }
    ScopedWindowDc(const ScopedWindowDc&) = delete;
    ScopedWindowDc& operator=(const ScopedWindowDc&) = delete;

    HDC get() const { return m_deviceContext; }

private:
    HWND m_window;
    HDC m_deviceContext;
};

HRESULT PrintWindowTo(HWND source, SIZE size, ScopedBitmap& bitmap, ScopedMemoryDc& memoryDc) {
    const ScopedWindowDc windowDc(source);
    if (windowDc.get() == nullptr) {
        return Traced(E_FAIL, L"GetDC(source)");
    }
    memoryDc.reset(CreateCompatibleDC(windowDc.get()));
    bitmap.reset(CreateCompatibleBitmap(windowDc.get(), size.cx, size.cy));
    if (!memoryDc || !bitmap) {
        return Traced(LastErrorAsHResult(), L"CreateCompatibleBitmap");
    }
    SelectObject(memoryDc.get(), bitmap.get());
    if (!PrintWindow(source, memoryDc.get(), kPrintClientOnly | kPrintRenderFullContent)) {
        return Traced(LastErrorAsHResult(), L"PrintWindow");
    }
    return S_OK;
}

HBITMAP CreateOutputBitmap(HDC reference, SIZE size) {
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = size.cx;
    info.bmiHeader.biHeight = size.cy;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = kBitsPerPixel;
    info.bmiHeader.biCompression = BI_RGB;
    void* pixels = nullptr;
    return CreateDIBSection(reference, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
}

// 視窗依縮放比例顯示，輸出一律回到工作階段的解析度
HRESULT CaptureAtOutputSize(HWND source, SIZE outputSize, ScopedBitmap& outputBitmap) {
    RECT client{};
    if (!GetClientRect(source, &client)) {
        return Traced(LastErrorAsHResult(), L"GetClientRect(source)");
    }
    const SIZE sourceSize{client.right - client.left, client.bottom - client.top};
    if (sourceSize.cx <= 0 || sourceSize.cy <= 0) {
        return Traced(E_FAIL, L"source window is empty");
    }

    ScopedBitmap capturedBitmap;
    ScopedMemoryDc capturedDc;
    const HRESULT printResult = PrintWindowTo(source, sourceSize, capturedBitmap, capturedDc);
    if (FAILED(printResult)) {
        return printResult;
    }

    outputBitmap.reset(CreateOutputBitmap(capturedDc.get(), outputSize));
    const ScopedMemoryDc outputDc(CreateCompatibleDC(capturedDc.get()));
    if (!outputBitmap || !outputDc) {
        return Traced(LastErrorAsHResult(), L"CreateDIBSection");
    }
    SelectObject(outputDc.get(), outputBitmap.get());
    SetStretchBltMode(outputDc.get(), HALFTONE);
    SetBrushOrgEx(outputDc.get(), 0, 0, nullptr);
    if (!StretchBlt(outputDc.get(), 0, 0, outputSize.cx, outputSize.cy, capturedDc.get(), 0, 0, sourceSize.cx,
                    sourceSize.cy, SRCCOPY)) {
        return Traced(LastErrorAsHResult(), L"StretchBlt");
    }
    return S_OK;
}

// 檔名帶到秒，同一秒內連按時加上序號，避免覆蓋前一張
std::wstring BuildUniquePath(const std::wstring& folder) {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    const std::wstring stem = std::format(L"{} {:04}-{:02}-{:02} {:02}.{:02}.{:02}", Text(TextId::ScreenshotFileNamePrefix), now.wYear,
                                          now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond);
    std::wstring path = std::format(L"{}\\{}{}", folder, stem, kScreenshotFileExtension);
    for (int sequence = 2; GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; ++sequence) {
        path = std::format(L"{}\\{} ({}){}", folder, stem, sequence, kScreenshotFileExtension);
    }
    return path;
}

HRESULT GetDesktopFolder(std::wstring& folder) {
    wchar_t* rawPath = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &rawPath);
    const ScopedShellString path(rawPath);
    if (FAILED(result)) {
        return Traced(result, L"SHGetKnownFolderPath(Desktop)");
    }
    folder = path.get();
    return S_OK;
}

HRESULT WritePng(HBITMAP bitmap, const std::wstring& path) {
    CComPtr<IWICImagingFactory> factory;
    HRESULT result = factory.CoCreateInstance(CLSID_WICImagingFactory);
    if (FAILED(result)) {
        return Traced(result, L"CoCreateInstance(WICImagingFactory)");
    }

    CComPtr<IWICBitmap> source;
    result = factory->CreateBitmapFromHBITMAP(bitmap, nullptr, WICBitmapIgnoreAlpha, &source);
    if (FAILED(result)) {
        return Traced(result, L"CreateBitmapFromHBITMAP");
    }

    CComPtr<IWICStream> stream;
    result = factory->CreateStream(&stream);
    if (SUCCEEDED(result)) {
        result = stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE);
    }
    if (FAILED(result)) {
        return Traced(result, L"IWICStream::InitializeFromFilename");
    }

    CComPtr<IWICBitmapEncoder> encoder;
    result = factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder);
    if (SUCCEEDED(result)) {
        result = encoder->Initialize(stream, WICBitmapEncoderNoCache);
    }
    if (FAILED(result)) {
        return Traced(result, L"IWICBitmapEncoder::Initialize");
    }

    CComPtr<IWICBitmapFrameEncode> frame;
    result = encoder->CreateNewFrame(&frame, nullptr);
    if (SUCCEEDED(result)) {
        result = frame->Initialize(nullptr);
    }
    if (FAILED(result)) {
        return Traced(result, L"IWICBitmapFrameEncode::Initialize");
    }

    result = frame->WriteSource(source, nullptr);
    if (SUCCEEDED(result)) {
        result = frame->Commit();
    }
    if (SUCCEEDED(result)) {
        result = encoder->Commit();
    }
    return Traced(result, L"write PNG");
}

}  // namespace

HRESULT SaveWindowToDesktop(HWND source, SIZE outputSize) {
    ScopedBitmap capture;
    HRESULT result = CaptureAtOutputSize(source, outputSize, capture);
    if (FAILED(result)) {
        return result;
    }

    std::wstring desktopFolder;
    result = GetDesktopFolder(desktopFolder);
    if (FAILED(result)) {
        return result;
    }
    const std::wstring path = BuildUniquePath(desktopFolder);
    result = WritePng(capture.get(), path);
    if (FAILED(result)) {
        // 編碼中途失敗會留下空的或殘缺的檔案；寫入用的資料流已在 WritePng 結束時釋放，可以刪除
        if (!DeleteFileW(path.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND) {
            TraceFailure(L"DeleteFile(partial screenshot)", LastErrorAsHResult());
        }
    }
    return result;
}

}  // namespace simulator
