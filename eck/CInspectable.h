#pragma once
#include "CUnknown.h"

#include <inspectable.h>

ECK_NAMESPACE_BEGIN
namespace Detail
{
    template<class TTuple, size_t... I>
    EckInline void InternalWriteIid(IID* p, std::index_sequence<I...>) noexcept
    {
        ((*p++ = __uuidof(std::tuple_element_t<I, TTuple>)), ...);
    }

    template<class TTuple>
    EckInline void WriteIid(IID* p) noexcept
    {
        InternalWriteIid<TTuple>(
            p, std::make_index_sequence<std::tuple_size_v<TTuple>>{});
    }
}

namespace InspectableTraits
{
    template<class T>
    struct Iids
    {
        using TTuple = std::tuple<>;
    };
}

#define ECK_DEF_INSPECTABLE_IIDS(TClass, ...)       \
    template<>                                       \
    struct InspectableTraits::Iids<TClass>           \
    {                                                \
        using TTuple = std::tuple<__VA_ARGS__>;      \
    }

template<CcpComInterface... Is>
EckInlineNd HRESULT InspectableQueryInterface(
    auto* pThis, REFIID riid, void** ppvObject) noexcept
{
    if (!ppvObject)
        return E_POINTER;
    if (riid == IID_IInspectable)
    {
        using I = std::tuple_element_t<0, std::tuple<Is...>>;
        *ppvObject = static_cast<I*>(pThis);
        pThis->AddRef();
        return S_OK;
    }
    return UnknownQueryInterface<Is...>(pThis, riid, ppvObject);
}

template<class TThis, CcpComInterface... Is>
class __declspec(novtable) CInspectable : public Is...
{
protected:
    ULONG m_cRef{ 1ul };
public:
    STDMETHODIMP_(ULONG) AddRef() override
    {
        return InterlockedIncrement(&m_cRef);
    }
    STDMETHODIMP_(ULONG) Release() override
    {
        const auto cRef = InterlockedDecrement(&m_cRef);
        if (cRef == 0)
            delete static_cast<TThis*>(this);
        return cRef;
    }
    STDMETHODIMP QueryInterface(REFIID riid, void** ppvObject) override
    {
        return InspectableQueryInterface<Is...>(this, riid, ppvObject);
    }

    STDMETHODIMP GetIids(ULONG* pcIids, IID** pIids) override
    {
        if (pcIids) *pcIids = 0;
        if (pIids) *pIids = nullptr;
        if (!pcIids || !pIids)
            return E_POINTER;

        using TTuple = typename InspectableTraits::Iids<TThis>::TTuple;
        constexpr ULONG Count = std::tuple_size_v<TTuple>;
        if constexpr (Count == 0)
            return S_OK;
        const auto p = (IID*)CoTaskMemAlloc(sizeof(IID) * Count);
        if (!p)
            return E_OUTOFMEMORY;
        Detail::WriteIid<TTuple>(p);
        *pcIids = Count;
        *pIids = p;
        return S_OK;
    }


    STDMETHODIMP GetRuntimeClassName(HSTRING* phsClassName) override
    {
        if (phsClassName)
            *phsClassName = nullptr;
        return E_NOTIMPL;
    }

    STDMETHODIMP GetTrustLevel(TrustLevel* pTrustLevel) override
    {
        if (!pTrustLevel)
            return E_POINTER;
        *pTrustLevel = BaseTrust;
        return S_OK;
    }
};
ECK_NAMESPACE_END