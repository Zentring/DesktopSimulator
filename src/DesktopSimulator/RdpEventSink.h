#pragma once

#include "RdpImport.h"

#include <atomic>

#include "RdpSessionObserver.h"

namespace simulator {

// 接收 IMsTscAxEvents 的外送事件並轉給 RdpSessionObserver
class RdpEventSink final : public IDispatch {
public:
    explicit RdpEventSink(RdpSessionObserver& observer);

    // IUnknown
    STDMETHODIMP QueryInterface(REFIID interfaceId, void** object) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    // IDispatch
    STDMETHODIMP GetTypeInfoCount(UINT* count) override;
    STDMETHODIMP GetTypeInfo(UINT index, LCID locale, ITypeInfo** typeInfo) override;
    STDMETHODIMP GetIDsOfNames(REFIID interfaceId, LPOLESTR* names, UINT nameCount, LCID locale,
                               DISPID* dispatchIds) override;
    STDMETHODIMP Invoke(DISPID dispatchId, REFIID interfaceId, LCID locale, WORD flags,
                        DISPPARAMS* parameters, VARIANT* result, EXCEPINFO* exception,
                        UINT* argumentError) override;

private:
    RdpSessionObserver& m_observer;
    std::atomic<ULONG> m_referenceCount{0};
};

}  // namespace simulator
