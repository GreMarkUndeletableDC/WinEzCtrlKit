#pragma once
#include "CSrwLock.h"
#include "ThreadPool.h"
#include "Check.h"
#include "ThreadContext.h"

#include <stop_token>

ECK_NAMESPACE_BEGIN
struct XptCoroutineCanceled {};

struct FCoroCanceller
{
    using F = void(*)(void* pCtx) noexcept;

    F pfn{};
    void* pCtx{};

    void operator()() const noexcept
    {
        if (pfn) pfn(pCtx);
    }
};

using TCoroCancellationCallback = std::stop_callback<FCoroCanceller>;

// --

class CoroPromiseBase
{
public:
    enum class State : BYTE
    {
        Initial,
        HasNext,
        Completed,
    };
private:
    std::atomic<int> m_cRef{ 2 };
    std::atomic<State> m_eState{ State::Initial };
    std::atomic<bool> m_bCanceled{};
    std::atomic<bool> m_bThrow{};
    std::coroutine_handle<> m_hCoroNext{};
    std::exception_ptr m_Exception{};
    std::stop_source m_StopSource{};
    std::stop_token m_StopToken{ m_StopSource.get_token() };
public:
    constexpr auto initial_suspend() noexcept
    {
        return std::suspend_never{};
    }

    auto final_suspend() noexcept
    {
        struct Awaiter
        {
            CoroPromiseBase& Pro;

            constexpr bool await_ready() const noexcept { return false; }
            bool await_suspend(std::coroutine_handle<>) const noexcept
            {
                if (Pro.m_eState.exchange(
                    State::Completed, std::memory_order_acq_rel) == State::HasNext)
                    Pro.m_hCoroNext.resume();
                return !!Pro.Dereference();
            }
            constexpr void await_resume() const noexcept {}
        };
        return Awaiter{ *this };
    }

    void unhandled_exception() noexcept
    {
        m_Exception = std::current_exception();
        try
        {
            std::rethrow_exception(m_Exception);
        }
        catch (XptCoroutineCanceled)
        {
            m_bCanceled.store(true, std::memory_order_relaxed);
        }
        catch (...)
        {
            m_bThrow.store(true, std::memory_order_relaxed);
        }
    }

    int Reference() noexcept
    {
        return m_cRef.fetch_add(1, std::memory_order_release) + 1;
    }

    int Dereference() noexcept
    {
        return m_cRef.fetch_sub(1, std::memory_order_release) - 1;
    }

    bool SetNextCoroutine(std::coroutine_handle<> hCoroNext_) noexcept
    {
        m_hCoroNext = hCoroNext_;
        auto e{ State::Initial };
        if (m_eState.compare_exchange_strong(
            e,
            State::HasNext,
            std::memory_order_acq_rel,
            std::memory_order_acquire))
            return true;
        EckCheckBool(e == State::Completed, L"Multi-awaiter");
        return false;
    }

    bool IsCompleted() const noexcept
    {
        return m_eState.load(std::memory_order_acquire) == State::Completed;
    }

    bool TryCancel() noexcept
    {
        if (m_eState.load(std::memory_order_acquire) == State::Completed)
            return false;
        if (m_bCanceled.exchange(true, std::memory_order_acq_rel))
            return false;
        m_StopSource.request_stop();
        return true;
    }

    bool IsCanceled() const noexcept
    {
        return m_bCanceled.load(std::memory_order_acquire);
    }

    void Rethrow() const
    {
        if (m_bThrow.load(std::memory_order_acquire))
            std::rethrow_exception(m_Exception);
    }

    EckInlineNdCe auto& GetStopToken() const noexcept { return m_StopToken; }
};

template<class TProgress>
class CoroPromiseBaseWithProgress : public CoroPromiseBase
{
public:
    using FOnProgress = std::function<void(TProgress)>;
private:
    CSrwLock m_Lock{};
    FOnProgress m_fnOnProgress{};
public:
    template<class T>
    EckInline void SetOnProgress(T&& fn) noexcept
    {
        const CSrwWriteGuard _{ m_Lock };
        m_fnOnProgress = std::forward<T>(fn);
    }

    template<class U>
        requires std::is_convertible_v<U, TProgress>
    void OnProgress(U&& Progress) noexcept
    {
        m_Lock.EnterWrite();
        if (!m_fnOnProgress)
        {
            m_Lock.LeaveWrite();
            return;
        }
        const auto fn{ m_fnOnProgress };
        m_Lock.LeaveWrite();
        fn(std::forward<U>(Progress));
    }
};

template<class TProgress>
using CoroPromiseBase_T = std::conditional_t<
    std::is_void_v<TProgress>,
    CoroPromiseBase,
    CoroPromiseBaseWithProgress<TProgress>>;

// --

template<class T>
struct CoroReturnValue
{
private:
    std::optional<T> m_RetVal{};
public:
    template<class U>
    void return_value(U&& Val)
    {
        m_RetVal.emplace(std::forward<U>(Val));
    }

    EckInlineNdCe auto& GetReturnValue() const noexcept { return m_RetVal; }
    EckInlineNdCe auto& GetReturnValue() noexcept { return m_RetVal; }
};

template<>
struct CoroReturnValue<void>
{
    constexpr void return_void() const noexcept {}
};

// --

namespace Detail
{
    struct CoroPromiseTokenAwaiter_T {};
}

template<class TReturn = void, class TProgress = void>
class CoroTask
{
public:
    struct promise_type;
private:
    std::coroutine_handle<promise_type> m_hCoroutine{};
public:
    struct promise_type : CoroPromiseBase_T<TProgress>, CoroReturnValue<TReturn>
    {
        CoroTask get_return_object() noexcept
        {
            return CoroTask{ std::coroutine_handle<promise_type>::from_promise(*this) };
        }

        template<class T>
        constexpr T&& await_transform(T&& Awaitable) const noexcept
        {
            return std::forward<T>(Awaitable);
        }

        auto await_transform(Detail::CoroPromiseTokenAwaiter_T) noexcept
        {
            struct Token
            {
                promise_type& Pro;

                constexpr bool await_ready() const noexcept { return true; }
                constexpr void await_suspend(std::coroutine_handle<>) const noexcept {};
                constexpr Token await_resume() const noexcept { return *this; }

                EckInlineNdCe auto& GetPromise() const noexcept { return Pro; }
                EckInlineNdCe auto& GetPromise() noexcept { return Pro; }
                EckInlineNd auto GetCoroutineHandle() const noexcept
                {
                    return std::coroutine_handle<promise_type>::from_promise(Pro);
                }
            };
            return Token{ *this };
        }
    };

    auto operator co_await() const noexcept
    {
        struct Awaiter
        {
            promise_type& Pro;

            bool await_ready() const noexcept { return Pro.IsCompleted(); }
            bool await_suspend(std::coroutine_handle<> h) const noexcept
            {
                return Pro.SetNextCoroutine(h);
            }
            void await_resume() const
            {
                Pro.Rethrow();
                if (Pro.IsCanceled())
                    throw XptCoroutineCanceled{};
            }
        };
        return Awaiter{ m_hCoroutine.promise() };
    }

    CoroTask() = default;
    CoroTask(std::coroutine_handle<promise_type> h) noexcept : m_hCoroutine{ h } {}
    CoroTask(const CoroTask& x) noexcept
    {
        if ((m_hCoroutine = x.m_hCoroutine))
            m_hCoroutine.promise().Reference();
    }

    CoroTask(CoroTask&& x) noexcept
    {
        std::swap(m_hCoroutine, x.m_hCoroutine);
    }

    CoroTask& operator=(const CoroTask& x) noexcept
    {
        CoroTask t{ x.m_hCoroutine };
        std::swap(t, *this);
        return *this;
    }

    CoroTask& operator=(CoroTask&& x) noexcept
    {
        std::swap(m_hCoroutine, x.m_hCoroutine);
        return *this;
    }

    ~CoroTask() noexcept
    {
        if (m_hCoroutine && !m_hCoroutine.promise().Dereference())
            m_hCoroutine.destroy();
    }

    void Wait() const noexcept
    {
        std::atomic<bool> b{};
        [](const CoroTask* p, std::atomic<bool>& b) noexcept -> CoroTask<>
            {
                co_await *p;
                b.store(true, std::memory_order_release);
                b.notify_all();
            }(this, b);
        b.wait(false, std::memory_order_acquire);
    }

    EckInlineNd auto GetHandle() const noexcept { return m_hCoroutine; }
    explicit operator bool() const noexcept { return !!m_hCoroutine; }

    // Forwarder

    EckInlineNd auto& GetPromise() const noexcept { return m_hCoroutine.promise(); }
    EckInlineNd auto& GetReturnValue() const noexcept { return GetPromise().GetReturnValue(); }
    EckInlineNd auto& GetReturnValue() noexcept { return GetPromise().GetReturnValue(); }
    EckInlineNd bool IsCompleted() const noexcept { return GetPromise().IsCompleted(); }
    EckInlineNd bool TryCancel() noexcept { return GetPromise().TryCancel(); }
    EckInlineNd bool IsCanceled() const noexcept { return GetPromise().IsCanceled(); }
    EckInlineNd auto& GetStopToken() const noexcept { return GetPromise().GetStopToken(); }
};

struct CoroTaskFireAndForget
{
    struct promise_type
    {
        constexpr CoroTaskFireAndForget get_return_object() const noexcept { return {}; }
        constexpr void return_void() const noexcept {}
        void unhandled_exception() const noexcept { EckBugCheck(BccException); }
        constexpr auto initial_suspend() const noexcept { return std::suspend_never{}; }
        constexpr auto final_suspend() const noexcept { return std::suspend_never{}; }
    };

    constexpr auto operator co_await() const noexcept { return std::suspend_never{}; }
};

template<class T>
    requires std::is_base_of_v<CoroPromiseBase, T>
auto CoroToPromiseBaseHandle(std::coroutine_handle<T> h) noexcept
{
    return std::coroutine_handle<CoroPromiseBase>::from_address(h.address());
}

namespace Detail
{
    class AwaiterResumeGate
    {
    public:
        // Initial -> Suspended -> ResumedDefault / ResumedCancellation
        // Initial -> ResumedEarly
        enum class State : BYTE
        {
            Initial,
            SuspendReturned,    // await_suspend已返回（近似）
            ResumedDefault,     // 已由默认来源恢复
            ResumedCancellation,// 已由取消回调恢复
            ResumedEarly,       // await_suspend返回前已请求恢复
        };
    private:
        std::atomic<State> m_eState{ State::Initial };
        std::coroutine_handle<> m_hCoroutine{};
    public:
        bool OnAwaitSuspend(std::coroutine_handle<> h) noexcept
        {
            m_hCoroutine = h;
            State e{ State::Initial };
            return m_eState.compare_exchange_strong(
                e, State::SuspendReturned, std::memory_order_acq_rel);
        }

        // NOTE 只能传入ResumedDefault或ResumedCancellation
        void TryResume(State eResumed) noexcept
        {
            State e{ m_eState.load(std::memory_order_acquire) };
            EckLoop()
            {
                if (e == State::SuspendReturned)
                {
                    if (m_eState.compare_exchange_strong(
                        e, eResumed, std::memory_order_acq_rel))
                    {
                        m_hCoroutine.resume();
                        return;
                    }
                }
                else if (e == State::Initial)
                {
                    if (m_eState.compare_exchange_strong(
                        e, State::ResumedEarly, std::memory_order_acq_rel))
                        return;
                }
                else
                    return;
            }
        }

        EckInlineNd State GetState() const noexcept
        {
            return m_eState.load(std::memory_order_acquire);
        }
    };

    class AwaiterTimer
    {
    private:
        CoroPromiseBase* m_pPro{};
        CTpTimer m_Timer{};
        CTpWork m_Work{};
        LONGLONG m_ms{};
        std::optional<TCoroCancellationCallback> m_Cancel{};
        AwaiterResumeGate m_Gate{};

        static void CALLBACK OnTimer(PTP_CALLBACK_INSTANCE, void* pCtx, PTP_TIMER) noexcept
        {
            ((AwaiterTimer*)pCtx)->m_Gate.TryResume(AwaiterResumeGate::State::ResumedDefault);
        }
        static void CALLBACK OnWork(PTP_CALLBACK_INSTANCE, void* pCtx, PTP_WORK) noexcept
        {
            ((AwaiterTimer*)pCtx)->m_Gate.TryResume(AwaiterResumeGate::State::ResumedCancellation);
        }

        static void OnCancel(void* p_) noexcept
        {
            const auto p = (AwaiterTimer*)p_;
            p->m_Timer.SetTimer2(nullptr, 0, 0);
            if (NT_SUCCESS(p->m_Work.Create(&OnWork, p)))
                p->m_Work.Submit();
            else
                p->m_Gate.TryResume(AwaiterResumeGate::State::ResumedCancellation);
        }
    public:
        explicit AwaiterTimer(LONGLONG ms) noexcept : m_ms{ ms } {}

        constexpr bool await_ready() const noexcept { return !m_ms; }

        template<class T>
        bool await_suspend(std::coroutine_handle<T> h) noexcept
        {
            m_pPro = &CoroToPromiseBaseHandle(h).promise();
            if (m_pPro->IsCanceled())
                return false;
            if (!NT_SUCCESS(m_Timer.Create(&OnTimer, this)))
                return false;
            m_Cancel.emplace(m_pPro->GetStopToken(), FCoroCanceller{ &OnCancel, this });
            m_Timer.SetTimer(m_ms * -10000ll, 0);
            return m_Gate.OnAwaitSuspend(h);
        }

        void await_resume()
        {
            if (m_pPro && m_pPro->IsCanceled())
                throw XptCoroutineCanceled{};
        }

        ~AwaiterTimer() noexcept
        {
            m_Cancel.reset();
            const auto eState = m_Gate.GetState();
            if (eState != AwaiterResumeGate::State::ResumedDefault && m_Timer.GetTimer())
                m_Timer.Wait(true);
            if (eState != AwaiterResumeGate::State::ResumedCancellation && m_Work.GetWork())
                m_Work.Wait(true);
        }
    };

    class AwaiterWaitableObject
    {
    private:
        CoroPromiseBase* m_pPro{};
        CTpWait m_Wait{};
        CTpWork m_Work{};
        HANDLE m_hWaitable{};
        LONGLONG m_msTimeout{};
        std::optional<TCoroCancellationCallback> m_Cancel{};
        AwaiterResumeGate m_Gate{};

        static void CALLBACK OnWait(PTP_CALLBACK_INSTANCE, void* pCtx, PTP_WAIT, TP_WAIT_RESULT) noexcept
        {
            ((AwaiterWaitableObject*)pCtx)->m_Gate.TryResume(AwaiterResumeGate::State::ResumedDefault);
        }
        static void CALLBACK OnWork(PTP_CALLBACK_INSTANCE, void* pCtx, PTP_WORK) noexcept
        {
            ((AwaiterWaitableObject*)pCtx)->m_Gate.TryResume(AwaiterResumeGate::State::ResumedCancellation);
        }

        static void OnCancel(void* pCtx) noexcept
        {
            const auto p = (AwaiterWaitableObject*)pCtx;
            p->m_Wait.SetWaitEx(nullptr);
            if (NT_SUCCESS(p->m_Work.Create(&OnWork, pCtx)))
                p->m_Work.Submit();
            else
                p->m_Gate.TryResume(AwaiterResumeGate::State::ResumedCancellation);
        }
    public:
        AwaiterWaitableObject(HANDLE h, LONGLONG ms) noexcept
            : m_hWaitable{ h }, m_msTimeout{ ms }
        {
        }

        constexpr bool await_ready() const noexcept { return !m_hWaitable || !m_msTimeout; }

        template<class T>
        bool await_suspend(std::coroutine_handle<T> h) noexcept
        {
            m_pPro = &CoroToPromiseBaseHandle(h).promise();
            if (m_pPro->IsCanceled())
                return false;
            if (m_Wait.Create(&OnWait, this) != STATUS_SUCCESS)
                return false;
            m_Cancel.emplace(m_pPro->GetStopToken(), FCoroCanceller{ &OnCancel, this });
            if (m_msTimeout == LLONG_MAX)
                m_Wait.SetWait(m_hWaitable);
            else
                m_Wait.SetWait(m_hWaitable, m_msTimeout * -10000ll);
            return m_Gate.OnAwaitSuspend(h);
        }

        void await_resume()
        {
            if (m_pPro && m_pPro->IsCanceled())
                throw XptCoroutineCanceled{};
        }

        ~AwaiterWaitableObject() noexcept
        {
            m_Cancel.reset();
            const auto eState = m_Gate.GetState();
            if (eState != AwaiterResumeGate::State::ResumedDefault && m_Wait.GetWait())
                m_Wait.Wait(true);
            if (eState != AwaiterResumeGate::State::ResumedCancellation && m_Work.GetWork())
                m_Work.Wait(true);
        }
    };
}

EckInline auto CoroGetPromiseToken() noexcept { return Detail::CoroPromiseTokenAwaiter_T{}; }

EckInline auto CoroResumeBackground() noexcept
{
    struct Awaiter
    {
        static void NTAPI
            _Function_class_(TP_CALLBACK_ROUTINE)
            Callback(PTP_CALLBACK_INSTANCE, void* pCtx) noexcept
        {
            std::coroutine_handle<>::from_address(pCtx).resume();
        }

        constexpr bool await_ready() const noexcept { return false; }
        void await_suspend(std::coroutine_handle<> h) const noexcept
        {
            TpSimpleTryPost(&Callback, h.address(), nullptr);
        }
        constexpr void await_resume() const noexcept {}
    };
    return Awaiter{};
}

// 正值为相对时间，负值为绝对时间
EckInline auto CoroSleep(LONGLONG ms) noexcept { return Detail::AwaiterTimer{ ms }; }

// 正值为相对时间，负值为绝对时间，LLONG_MAX为无限等待
EckInline auto CoroWait(HANDLE hWaitable, LONGLONG msTimeout = LLONG_MAX) noexcept
{
    return Detail::AwaiterWaitableObject{ hWaitable, msTimeout };
}

EckInline auto CoroCaptureUiThread(ThreadContext* ptc = nullptr) noexcept
{
    struct Awaiter
    {
    private:
        ThreadContext* m_ptc{};
        bool m_bWake{ true };
    public:
        constexpr Awaiter(ThreadContext* ptc) noexcept : m_ptc{ ptc }
        {
            EckCheckPointer(ptc);
        }

        constexpr bool await_ready() const noexcept { return false; }
        void await_suspend(std::coroutine_handle<> h) const noexcept
        {
            m_ptc->QueueCoroutine(h.address(), m_bWake);
        }
        constexpr void await_resume() const noexcept {}

        EckInlineNdCe auto GetThreadContext() const noexcept { return m_ptc; }
        EckInlineCe void SetWakeUiThread(bool bWake) noexcept { m_bWake = bWake; }
    };
    return Awaiter{ ptc ? ptc : TcCurrent() };
}
ECK_NAMESPACE_END