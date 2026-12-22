#pragma once
#include "ECK.h"

ECK_NAMESPACE_BEGIN
#define ECK_DEF_COM_INHERIT(I, ...) \
    template<>                      \
    struct Inherits<I>              \
    {                               \
        using TBaseTuple = std::tuple<__VA_ARGS__>; \
    }

namespace UnknownTraits
{
    template<class I>
    struct Inherits
    {
        using TBaseTuple = std::tuple<>;
    };

    ECK_DEF_COM_INHERIT(IStream, ISequentialStream);
#if !ECK_OPT_NO_DWRITE
    ECK_DEF_COM_INHERIT(IDWriteTextRenderer, IDWritePixelSnapping);
#endif
}

namespace Detail
{
    template<class I, class... Is>
    HRESULT QiCheck(
        auto* pThis, REFIID riid, void** ppvObject) noexcept;

    template<class T>
    struct QiCheckInherit {};

    template<class... Is>
    struct QiCheckInherit<std::tuple<Is...>>
    {
        EckInline HRESULT operator()(
            auto* pThis, REFIID riid, void** ppvObject) noexcept
        {
            if constexpr (sizeof...(Is))
                return QiCheck<Is...>(pThis, riid, ppvObject);
            return E_NOINTERFACE;
        }
    };

    template<class I, class... Is>
    EckInline HRESULT QiCheck(
        auto* pThis, REFIID riid, void** ppvObject) noexcept
    {
        if (riid == __uuidof(I))
        {
            *ppvObject = static_cast<I*>(pThis);
            pThis->AddRef();
            return S_OK;
        }

        using TTuple = UnknownTraits::Inherits<I>::TBaseTuple;
        if (SUCCEEDED(QiCheckInherit<TTuple>{}(pThis, riid, ppvObject)))
            return S_OK;

        if constexpr (sizeof...(Is))
            return QiCheck<Is...>(pThis, riid, ppvObject);
        return E_NOINTERFACE;
    }
}

template<CcpComInterface... Is>
EckInlineNd HRESULT UnknownQueryInterface(
    auto* pThis, REFIID riid, void** ppvObject) noexcept
{
    if (!ppvObject)
        return E_POINTER;
    if (riid == IID_IUnknown)
    {
        using I = std::tuple_element_t<0, std::tuple<Is...>>;
        *ppvObject = static_cast<I*>(pThis);
        pThis->AddRef();
        return S_OK;
    }
    if (SUCCEEDED(Detail::QiCheck<Is...>(pThis, riid, ppvObject)))
        return S_OK;
    *ppvObject = nullptr;
    return E_NOINTERFACE;
}

template<class TThis, CcpComInterface... Is>
class __declspec(novtable) CUnknown : public Is...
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
        return UnknownQueryInterface<Is...>(this, riid, ppvObject);
    }
};

// WARNING TBase必须虚析构
template<class TBase, CcpComInterface... Is>
class __declspec(novtable) CUnknownAppend : public TBase, public Is...
{
public:
    STDMETHODIMP_(ULONG) AddRef() override { return TBase::AddRef(); }
    STDMETHODIMP_(ULONG) Release() override { return TBase::Release(); }
    STDMETHODIMP QueryInterface(REFIID riid, void** ppvObject) override
    {
        const auto hr = TBase::QueryInterface(riid, ppvObject);
        if (SUCCEEDED(hr))
            return hr;
        return UnknownQueryInterface<Is...>(this, riid, ppvObject);
    }
};
ECK_NAMESPACE_END