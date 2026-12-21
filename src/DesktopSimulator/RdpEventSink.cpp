#include "RdpEventSink.h"

#include "ErrorText.h"

namespace simulator {
namespace {

// 以下數值取自 mstscax.dll 型別庫中 IMsTscAxEvents 的 dispatch id
constexpr DISPID kEventConnecting = 0x1;
constexpr DISPID kEventConnected = 0x2;
constexpr DISPID kEventLoginComplete = 0x3;
constexpr DISPID kEventDisconnected = 0x4;
constexpr DISPID kEventFatalError = 0xa;
constexpr DISPID kEventLogonError = 0x16;

// IDispatch 的參數是反向排列，第 0 個為最後一個參數
HRESULT ReadLongArgument(const DISPPARAMS* parameters, UINT reversedIndex, long& value) {
    if (parameters == nullptr || parameters->cArgs <= reversedIndex) {
        return DISP_E_BADPARAMCOUNT;
    }
    CComVariant converted;
    const HRESULT result = converted.ChangeType(VT_I4, &parameters->rgvarg[reversedIndex]);
    if (FAILED(result)) {
        return result;
    }
    value = converted.lVal;
    return S_OK;
}

}  // namespace

RdpEventSink::RdpEventSink(RdpSessionObserver& observer) : m_observer(observer) {}

STDMETHODIMP RdpEventSink::QueryInterface(REFIID interfaceId, void** object) {
    if (object == nullptr) {
        return E_POINTER;
    }
    // 連接點會用事件介面的 IID 來查詢接收端
    if (interfaceId == IID_IUnknown || interfaceId == IID_IDispatch ||
        interfaceId == DIID_IMsTscAxEvents) {
        *object = static_cast<IDispatch*>(this);
        AddRef();
        return S_OK;
    }
    *object = nullptr;
    return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) RdpEventSink::AddRef() {
    return ++m_referenceCount;
}

STDMETHODIMP_(ULONG) RdpEventSink::Release() {
    const ULONG remaining = --m_referenceCount;
    if (remaining == 0) {
        delete this;
    }
    return remaining;
}

STDMETHODIMP RdpEventSink::GetTypeInfoCount(UINT* count) {
    if (count == nullptr) {
        return E_POINTER;
    }
    *count = 0;
    return S_OK;
}

STDMETHODIMP RdpEventSink::GetTypeInfo(UINT, LCID, ITypeInfo**) {
    return E_NOTIMPL;
}

STDMETHODIMP RdpEventSink::GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) {
    return E_NOTIMPL;
}

STDMETHODIMP RdpEventSink::Invoke(DISPID dispatchId, REFIID, LCID, WORD, DISPPARAMS* parameters,
                                  VARIANT*, EXCEPINFO*, UINT*) {
    long argument = 0;
    switch (dispatchId) {
        case kEventConnecting:
            m_observer.OnConnecting();
            return S_OK;
        case kEventConnected:
            m_observer.OnConnected();
            return S_OK;
        case kEventLoginComplete:
            m_observer.OnLoginComplete();
            return S_OK;
        case kEventDisconnected: {
            const HRESULT result = ReadLongArgument(parameters, 0, argument);
            if (FAILED(result)) {
                return Traced(result, L"OnDisconnected argument");
            }
            m_observer.OnDisconnected(argument);
            return S_OK;
        }
        case kEventFatalError: {
            const HRESULT result = ReadLongArgument(parameters, 0, argument);
            if (FAILED(result)) {
                return Traced(result, L"OnFatalError argument");
            }
            m_observer.OnFatalError(argument);
            return S_OK;
        }
        case kEventLogonError: {
            const HRESULT result = ReadLongArgument(parameters, 0, argument);
            if (FAILED(result)) {
                return Traced(result, L"OnLogonError argument");
            }
            m_observer.OnLogonError(argument);
            return S_OK;
        }
        default:
            // 其餘事件目前用不到，忽略即可
            return S_OK;
    }
}

}  // namespace simulator
