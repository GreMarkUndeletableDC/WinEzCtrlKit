#pragma once
#include "CUnknown.h"
#include "ComPtr.h"

#include <windows.foundation.collections.h>

ECK_NAMESPACE_BEGIN
namespace Detail
{
    template<class T>
    struct InvokeTraits;

    template<class C, class R, class... TArgs>
    struct InvokeTraits<R(STDMETHODCALLTYPE C::*)(TArgs...)>
    {
        using TSignature = R(TArgs...);
    };
    template<class C, class R, class... TArgs>
    struct InvokeTraits<R(STDMETHODCALLTYPE C::*)(TArgs...) noexcept>
    {
        using TSignature = R(TArgs...);
    };

    template<class I, class F, class TSignature>
    class CHandlerBase;

    template<CcpComInterface I, class F, class R, class... TArgs>
    class CHandlerBase<I, F, R(TArgs...)> :
        public CUnknown<CHandlerBase<I, F, R(TArgs...)>, I>
    {
        static_assert(std::is_invocable_v<F&, TArgs...>);
    protected:
        F m_Fn;
    public:
        template<class G>
            requires std::constructible_from<F, G&&>
        explicit CHandlerBase(G&& Fn) noexcept(std::is_nothrow_constructible_v<F, G&&>)
            : m_Fn(std::forward<G>(Fn))
        {
        }

        STDMETHODIMP Invoke(TArgs... args) noexcept override
        {
            using TResult = std::invoke_result_t<F&, TArgs...>;
            if constexpr (std::is_void_v<TResult>)
            {
                std::invoke(m_Fn, static_cast<TArgs&&>(args)...);
                return S_OK;
            }
            else
            {
                static_assert(std::is_same_v<TResult, HRESULT>);
                return std::invoke(m_Fn, static_cast<TArgs&&>(args)...);
            }
        }
    };
}

template<CcpComInterface I, class F>
EckInlineNd auto MakeComEventHandler(F&& Fn) noexcept
{
    using THandler = Detail::CHandlerBase<
        I,
        std::decay_t<F>,
        typename Detail::InvokeTraits<decltype(&I::Invoke)>::TSignature>;
    ComPtr<THandler> p;
    p.Attach(new THandler{ std::forward<F>(Fn) });
    return p;
}

template<class TSender, class TArgs, class F>
EckInlineNd auto MakeComTypedEventHandler(F&& Fn) noexcept
{
    using I = ABI::Windows::Foundation::ITypedEventHandler<TSender, TArgs>;
    return MakeComEventHandler<I>(std::forward<F>(Fn));
}
ECK_NAMESPACE_END