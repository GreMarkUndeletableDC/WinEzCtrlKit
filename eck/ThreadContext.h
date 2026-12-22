#pragma once
#include "CSrwLock.h"
#include "WindowHelper.h"


#if !ECK_OPT_NO_DCOMP
#  include <dcomp.h>
#endif // !ECK_OPT_NO_DCOMP

#if ECK_OPT_DCOMP_WIN10
#  include <roapi.h>
#  include <windows.ui.composition.desktop.h>
#  include <windows.ui.composition.interop.h>
#endif // ECK_OPT_DCOMP_WIN10

#if ECK_OPT_DISPATCHER_QUEUE
#include <DispatcherQueue.h>
#endif // ECK_OPT_DISPATCHER_QUEUE

#include <coroutine>

ECK_NAMESPACE_BEGIN
#if ECK_OPT_DCOMP_WIN10
namespace wuc = ABI::Windows::UI::Composition;
#endif // ECK_OPT_DCOMP_WIN10

namespace Detail
{
    struct QueuedCallback
    {
        std::variant<std::function<void()>, void*> Callback{};

        void operator()() noexcept
        {
            if (Callback.index() == 0)
                std::get<0>(Callback)();
            else
                std::coroutine_handle<>::from_address(std::get<1>(Callback)).resume();
        }
    };
}

class CWindow;
struct ThreadContext;

using FWindowCreating = void(*)(HWND hWnd, CBT_CREATEWNDW* pcs, ThreadContext* ptc);

// 冒泡消息类别
enum : BYTE
{
    BBWM_INPUT = 1u << 0,   // 冒泡输入消息
    BBWM_NOTIFY = 1u << 1,  // 冒泡通知消息
    BBWM_ALL = 1u << 2,     // 冒泡所有消息，一般不使用
    // EckWindowProcedure不应调用CWindow::BubbleMessage，由应用程序自行处理
    // 此时上述所有标志失效
    BBWM_DEF_NO_BUBBLE = 1u << 3,
};


struct ThreadContext
{
    struct WINDOW
    {
        CWindow* pWnd;
        bool bTopLevel;
        BYTE uBubbleFlags;
    };
    // -- 窗口映射
    std::unordered_map<HWND, WINDOW> hmWnd{};
    HHOOK hhkCbtCreate{};
    CWindow* pCurrWnd{};
    FWindowCreating pfnWndCreatingProc{};
    // -- 暗色处理
    // 不钩取GetSysColorBrush，因为它的返回值可以被删除，
    // 因此也不钩取GetSysColor，以免两个应得到相同结果函数的行为不同
    // 所有绘图操作显式使用下面的颜色字段，若某标准控件使用GetSysColor(Brush)，
    // 则通过子类化或其他方式修改
    HHOOK hhkCbtDarkMode{};
    COLORREF crText{};
    COLORREF crBack{};
    COLORREF crButtonFace{};
    COLORREF crBlue1{};
    COLORREF crGray1{};
    COLORREF crTip1{};
    COLORREF crHighlightText{}; // 用于高对比度主题
    // --
    // 是否允许暗色CBT钩子设置窗口，设为false可暂停Hook。
    // 注意：务必在打开文件对话框前暂停Hook
    bool bEnableDarkModeHook{ true };
    bool bAutoNcDark{ true };   // 自动调整非客户区暗色
    bool bAppDarkMode{};        // 当前是否处于暗色模式
    bool bEnterCallback{};      // 当前是否在回调中
    // -- 回调队列
    DWORD dwTid{};
    HHOOK hhkMsgFilter{};       // 在菜单、模态对话框、拖动选择等的消息循环中保持处理UI线程的回调
    std::deque<Detail::QueuedCallback> qCallback{};
    CSrwLock Lock{};
    // --
    // 当前线程的不可见幽灵窗口，ECK不使用此字段，此字段放置于此以便应用程序使用
    HWND hGhost{};
    // --
#if ECK_OPT_DISPATCHER_QUEUE
    ComPtr<ABI::Windows::System::IDispatcherQueue> pDispatcherQueue{};
    ComPtr<ABI::Windows::System::IDispatcherQueueController> pDispatcherQueueController{};
#endif // ECK_OPT_DISPATCHER_QUEUE
    // -- DirectComposition
#if !ECK_OPT_NO_DCOMP
    ComPtr<IDCompositionDevice> pDCompositionDevice{};
#endif // !ECK_OPT_NO_DCOMP
#  if ECK_OPT_DCOMP_WIN10
    ComPtr<wuc::ICompositor> pCompositor{};
    ComPtr<wuc::ICompositorInterop> pCompositorInterop{};
    ComPtr<wuc::Desktop::ICompositorDesktopInterop> pCompositorDesktopInterop{};
    ComPtr<wuc::ICompositionGraphicsDevice> pCompositionGraphicsDevice{};
#endif // ECK_OPT_DCOMP_WIN10

    void WmAdd(HWND hWnd, CWindow* pWnd, bool bTopLevel) noexcept
    {
        EckAssert(IsWindow(hWnd) && pWnd);
        hmWnd.insert(std::make_pair(hWnd,
            WINDOW{
                .pWnd = pWnd,
                .bTopLevel = bTopLevel
            }));
    }

    void WmRemove(HWND hWnd) noexcept
    {
        const auto it = hmWnd.find(hWnd);
        if (it != hmWnd.end())
            hmWnd.erase(it);
#ifdef _DEBUG
        else
        {
            EckDbgPrintFormat(L"** WARNING ** 从窗口映射中移除%p时失败。", hWnd);
            EckDbgBreak();
        }
#endif
    }

    CWindow* WmAt(HWND hWnd) const noexcept
    {
        const auto it = hmWnd.find(hWnd);
        if (it != hmWnd.end())
            return it->second.pWnd;
        return nullptr;
    }

    WINDOW* WmAtInternal(HWND hWnd) noexcept
    {
        const auto it = hmWnd.find(hWnd);
        if (it != hmWnd.end())
            return &it->second;
        return nullptr;
    }

    // BBWM_*
    void WmSetBubbleFlags(HWND hWnd, BYTE uFlags) noexcept
    {
        const auto it = hmWnd.find(hWnd);
        if (it != hmWnd.end())
            it->second.uBubbleFlags = uFlags;
    }

    void TwmMarkTopLevel(HWND hWnd, bool bTopLevel) noexcept
    {
        const auto it = hmWnd.find(hWnd);
        if (it != hmWnd.end())
            it->second.bTopLevel = bTopLevel;
    }

    WINDOW TwmAt(HWND hWnd) noexcept
    {
        const auto it = hmWnd.find(hWnd);
        if (it != hmWnd.end())
            return it->second;
        else
            return {};
    }

    void TwmEnableNcDarkMode(bool bDark) noexcept
    {
#if !ECK_OPT_NO_DARKMODE
        for (const auto& e : hmWnd)
        {
            if (e.second.bTopLevel)
                EnableWindowNcDarkMode(e.first, bDark);
        }
#endif // !ECK_OPT_NO_DARKMODE
    }

    void TwmBroadcastThemeChanged() noexcept
    {
#if !ECK_OPT_NO_DARKMODE
        for (const auto& [hWnd, Wnd] : hmWnd)
        {
            if (!Wnd.bTopLevel)
                continue;
            // WM_THEMECHANGED
            // wParam
            //  改变的部分，分为高低WORD两个代码，-1表示所有，0似乎是无效值。
            //  DUser借助此进行主题句柄缓存，见
            //  comctl32!DirectUI::ThemeHandleCache::FlushHandles
            // lParam - 一组位标志
            if (GetWindowLongPtrW(hWnd, GWL_STYLE) & WS_VISIBLE)
            {
                SendMessageW(hWnd, WM_SETREDRAW, false, 0);
                SendMessageW(hWnd, WM_THEMECHANGED, WPARAM(-1), 0);
                BroadcastChildrenMessage(hWnd, WM_THEMECHANGED, WPARAM(-1), 0);
                SendMessageW(hWnd, WM_SETREDRAW, true, 0);
                RedrawWindow(hWnd, nullptr, nullptr,
                    RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
            }
            else
            {
                SendMessageW(hWnd, WM_THEMECHANGED, WPARAM(-1), 0);
                BroadcastChildrenMessage(hWnd, WM_THEMECHANGED, WPARAM(-1), 0);
            }
        }
#endif // !ECK_OPT_NO_DARKMODE
    }

    void UpdateDefaultColor() noexcept
    {
        bAppDarkMode = GetItemsViewForeBackColor(crText, crBack);
        crButtonFace = (bAppDarkMode ? 0x303030 : GetSysColor(COLOR_BTNFACE));
        crBlue1 = (bAppDarkMode ? RGB(0, 168, 255) : RGB(0, 51, 153));
        crGray1 = (bAppDarkMode ? RGB(180, 180, 180) : GetSysColor(COLOR_GRAYTEXT));
        crTip1 = (bAppDarkMode ? RGB(131, 162, 198) : RGB(97, 116, 139));
        HIGHCONTRASTW hc{ sizeof(hc) };
        if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, false) &&
            (hc.dwFlags & HCF_HIGHCONTRASTON))
            crHighlightText = GetSysColor(COLOR_HIGHLIGHTTEXT);
        else
            crHighlightText = crText;
    }

    template<std::invocable F>
    void QueueCallback(F&& Fn, bool bWake = true) noexcept
    {
        {
            const CSrwWriteGuard _{ Lock };
            qCallback.emplace_back(std::function<void()>{ std::forward<F>(Fn) });
        }
        if (bWake)
            PostThreadMessageW(dwTid, WM_NULL, 0, 0);
    }
    void QueueCoroutine(void* pCoro, bool bWake = true) noexcept
    {
        {
            const CSrwWriteGuard _{ Lock };
            qCallback.emplace_back(pCoro);
        }
        if (bWake)
            PostThreadMessageW(dwTid, WM_NULL, 0, 0);
    }

    void DoCallback() noexcept
    {
        if (bEnterCallback)
            return;
        Lock.EnterWrite();
        while (!qCallback.empty())
        {
            auto Top{ std::move(qCallback.front()) };
            qCallback.pop_front();
            Lock.LeaveWrite();

            bEnterCallback = true;
            Top();
            bEnterCallback = false;

            Lock.EnterWrite();
        }
        Lock.LeaveWrite();
    }

    HWND CreateGhostWindow(bool bMsgOnly = false) noexcept
    {
        if (hGhost)
            return hGhost;
        hGhost = CreateWindowExW(
            0, WCN_DUMMY, nullptr, WS_POPUP,
            -32000, -32000, 0, 0,
            bMsgOnly ? HWND_MESSAGE : nullptr,
            nullptr, g_hInstance, nullptr);
        return hGhost;
    }

    HRESULT InitializeDispatcherQueue() noexcept
    {
#if ECK_OPT_DISPATCHER_QUEUE
        HRESULT hr;
        if (pDispatcherQueueController)
            return S_FALSE;
        DispatcherQueueOptions Options{ sizeof(Options) };
        Options.apartmentType = DQTAT_COM_STA;
        Options.threadType = DQTYPE_THREAD_CURRENT;
        hr = CreateDispatcherQueueController(
            Options, &pDispatcherQueueController);
        if (FAILED(hr))
            return hr;
        hr = pDispatcherQueueController->get_DispatcherQueue(&pDispatcherQueue);
        if (FAILED(hr))
            pDispatcherQueueController.Clear();
        return hr;
#else
        return E_NOTIMPL;
#endif // ECK_OPT_DISPATCHER_QUEUE
    }

    // 为本线程创建Win8风格DirectComposition设备。
    // 函数首先尝试调用DCompositionCreateDevice2，
    // 若不可用或失败则回退调用DCompositionCreateDevice
    HRESULT CreateDCompositionDevice() noexcept
    {
#if !ECK_OPT_NO_DCOMP
        if (pDCompositionDevice)
            return S_FALSE;
#if !ECK_OPT_NO_D2D
        if (!g_pD2DDevice && !g_pDxgiDevice)
            return E_POINTER;
#else
        if (!g_pDxgiDevice)
            return E_POINTER;
#endif // !ECK_OPT_NO_D2D
        static const HMODULE hModDComp = []() noexcept
        {
            const auto hMod = GetModuleHandleW(L"dcomp.dll");
            return hMod ? hMod : LoadLibraryW(L"dcomp.dll");
        }();
        if (!hModDComp)
            return HRESULT_FROM_WIN32(NaGetLastError());
        using FCreateDCompositionDevice = HRESULT(WINAPI*)(IDXGIDevice*, REFIID, void**);
        using FCreateDCompositionDevice2 = HRESULT(WINAPI*)(IUnknown*, REFIID, void**);
        const auto pfn = (FCreateDCompositionDevice)
            GetProcAddress(hModDComp, "DCompositionCreateDevice");
        const auto pfn2 = (FCreateDCompositionDevice2)
            GetProcAddress(hModDComp, "DCompositionCreateDevice2");

        ComPtr<IDCompositionDevice> pDevice;
        HRESULT hr = E_NOTIMPL;
        if (pfn2)
        {
#if !ECK_OPT_NO_D2D
            if (g_pD2DDevice)
                hr = pfn2(g_pD2DDevice, IID_PPV_ARGS(&pDevice));
            else
#endif // !ECK_OPT_NO_D2D
                hr = pfn2(g_pDxgiDevice, IID_PPV_ARGS(&pDevice));
        }
        if (FAILED(hr) && pfn)
            hr = pfn(g_pDxgiDevice, IID_PPV_ARGS(&pDevice));
        if (SUCCEEDED(hr))
            pDCompositionDevice = std::move(pDevice);
        return hr;
#else
        return E_NOTIMPL;
#endif // !ECK_OPT_NO_DCOMP
    }

    // 为本线程创建Win10风格DirectComposition合成器。
    // 当前线程必须已初始化DispatcherQueue，DirectComposition使用其完成自动批提交
    HRESULT CreateDCompositionCompositor() noexcept
    {
#if ECK_OPT_DCOMP_WIN10
        if (pCompositor)
            return S_FALSE;
#if !ECK_OPT_NO_D2D
        if (!g_pD2DDevice && !g_pDxgiDevice)
            return E_POINTER;
#else
        if (!g_pDxgiDevice)
            return E_POINTER;
#endif // !ECK_OPT_NO_D2D
        HRESULT hr;

        HSTRING ClassName;
        HSTRING_HEADER Dummy;
        hr = WindowsCreateStringReference(
            EckArgString(L"Windows.UI.Composition.Compositor"),
            &Dummy,
            &ClassName);
        if (FAILED(hr))
            return hr;
        if (!ClassName)// IntelliSense
            return E_UNEXPECTED;

        ComPtr<IInspectable> pObject;
        hr = RoActivateInstance(ClassName, &pObject);
        if (FAILED(hr))
            return hr;

        ComPtr<wuc::ICompositor> pCompositorTemp;
        ComPtr<wuc::ICompositorInterop> pCompositorInteropTemp;
        ComPtr<wuc::Desktop::ICompositorDesktopInterop> pCompositorDesktopInteropTemp;
        hr = pObject.As(pCompositorTemp);
        if (FAILED(hr))
            return hr;
        hr = pObject.As(pCompositorInteropTemp);
        if (FAILED(hr))
            return hr;
        hr = pObject.As(pCompositorDesktopInteropTemp);
        if (FAILED(hr))
            return hr;

        ComPtr<wuc::ICompositionGraphicsDevice> pCompositionGraphicsDeviceTemp;
#if !ECK_OPT_NO_D2D
        if (g_pD2DDevice)
            hr = pCompositorInteropTemp->CreateGraphicsDevice(
                g_pD2DDevice, &pCompositionGraphicsDeviceTemp);
        else
#endif // !ECK_OPT_NO_D2D
            hr = pCompositorInteropTemp->CreateGraphicsDevice(
                g_pDxgiDevice, &pCompositionGraphicsDeviceTemp);
        if (FAILED(hr))
            return hr;

        pCompositor = std::move(pCompositorTemp);
        pCompositorInterop = std::move(pCompositorInteropTemp);
        pCompositorDesktopInterop = std::move(pCompositorDesktopInteropTemp);
        pCompositionGraphicsDevice = std::move(pCompositionGraphicsDeviceTemp);
        return S_OK;
#else
        return E_NOTIMPL;
#endif // ECK_OPT_DCOMP_WIN10
    }
};

DWORD TcTlsSlot() noexcept;

EckInlineNd ThreadContext* TcCurrent() noexcept
{
    return (ThreadContext*)TlsGetValue(TcTlsSlot());
}

namespace Detail
{
#if !ECK_OPT_NO_DARKMODE
    inline LRESULT CALLBACK HookCbtDarkMode(int iCode, WPARAM wParam, LPARAM lParam) noexcept
    {
        constexpr static PCWSTR ThemeControl[]// 需要被设置主题的通用控件
        {
            WC_HEADERW,
            WC_LISTVIEWW,
            WC_BUTTONW,
            TOOLBARCLASSNAMEW,
            TOOLTIPS_CLASSW,
            WC_TREEVIEWW,
            UPDOWN_CLASSW,
            WC_SCROLLBARW,
        };

        constexpr int ClassBufferSize = (int)std::max(
            {
                ARRAYSIZE(WC_HEADERW),
                ARRAYSIZE(WC_LISTVIEWW),
                ARRAYSIZE(WC_BUTTONW),
                ARRAYSIZE(TOOLBARCLASSNAMEW),
                ARRAYSIZE(TOOLTIPS_CLASSW),
                ARRAYSIZE(WC_TREEVIEWW),
                ARRAYSIZE(UPDOWN_CLASSW),
                ARRAYSIZE(WC_SCROLLBARW),
            }) + 1;

        const auto* const ptc = TcCurrent();
        if (iCode == HCBT_CREATEWND && ptc->bEnableDarkModeHook)
        {
            const auto pccw = (CBT_CREATEWNDW*)lParam;
            const auto hWnd = (HWND)wParam;
            AllowDarkModeForWindow(hWnd, true);

            const auto lResult = CallNextHookEx(ptc->hhkCbtDarkMode, iCode, wParam, lParam);
            if (!IsWindow(hWnd))
                return lResult;
            const bool bIntRes = IS_INTRESOURCE(pccw->lpcs->lpszClass);
            WCHAR szCls[ClassBufferSize];
            if (bIntRes)
                GetClassNameW(hWnd, szCls, ClassBufferSize);

            const auto itEnd = ThemeControl + ARRAYSIZE(ThemeControl);
            const auto it = std::find_if(ThemeControl, itEnd,
                [szCls, bIntRes, pccw](PCWSTR psz) noexcept
                {
                    if (bIntRes)
                        return TcsEqualI(szCls, psz);
                    return TcsEqualI(pccw->lpcs->lpszClass, psz);
                });

            if (it != itEnd)
            {
                if (it == ThemeControl + 0/*Header*/ ||
                    it == ThemeControl + 1/*ListView*/)
                    SetWindowTheme(hWnd, L"ItemsView", nullptr);
                else
                    SetWindowTheme(hWnd, L"Explorer", nullptr);
            }
            return lResult;
        }

        return CallNextHookEx(ptc->hhkCbtDarkMode, iCode, wParam, lParam);
    }
#endif // !ECK_OPT_NO_DARKMODE

    LRESULT CALLBACK HookCbtCreateWindow(int iCode, WPARAM wParam, LPARAM lParam) noexcept;
}

// 初始化线程上下文。
// 在调用线程上初始化线程上下文，在使用任何ECK窗口功能前必须调用此函数
inline void TcInitialize() noexcept
{
    EckAssert(!TcCurrent());
    const auto p = new ThreadContext{};
    TlsSetValue(TcTlsSlot(), p);
    p->UpdateDefaultColor();
    p->dwTid = NtCurrentThreadId32();
#if ECK_OPT_NO_DARKMODE
    p->bEnableDarkModeHook = false;
#else
    p->bEnableDarkModeHook = true;
    p->hhkCbtDarkMode = SetWindowsHookExW(WH_CBT,
        &Detail::HookCbtDarkMode, nullptr, p->dwTid);
#endif // ECK_OPT_NO_DARKMODE

    p->hhkMsgFilter = SetWindowsHookExW(WH_MSGFILTER,
        [](int iCode, WPARAM wParam, LPARAM lParam) noexcept -> LRESULT
        {
            const auto ptc = TcCurrent();
            ptc->DoCallback();
            return CallNextHookEx(ptc->hhkMsgFilter, iCode, wParam, lParam);
        }, nullptr, p->dwTid);
}

// 反初始化线程上下文。
// 调用此函数后不允许使用任何ECK窗口对象
inline void TcUninitialize() noexcept
{
    const auto p = TcCurrent();
    EckAssert(p);
#ifdef _DEBUG
    if (!p->hmWnd.empty())
    {
        EckDbgPrint(L"** WARNING ** 反初始化线程上下文时发现窗口映射表不为空");
        EckDbgBreak();
    }
#endif // _DEBUG
    UnhookWindowsHookEx(p->hhkCbtCreate);
    UnhookWindowsHookEx(p->hhkCbtDarkMode);
    UnhookWindowsHookEx(p->hhkMsgFilter);
    if (p->hGhost)
        DestroyWindow(p->hGhost);
    delete p;
    TlsSetValue(TcTlsSlot(), nullptr);
}

inline HHOOK TcPreCreateWindow(
    _In_ CWindow* pCurrWnd,
    _In_opt_ FWindowCreating pfnCreatingProc = nullptr) noexcept
{
    EckAssert(pCurrWnd);
    const auto ptc = TcCurrent();
    ptc->pCurrWnd = pCurrWnd;
    ptc->pfnWndCreatingProc = pfnCreatingProc;
    EckAssert(!ptc->hhkCbtCreate);
    ptc->hhkCbtCreate = SetWindowsHookExW(WH_CBT,
        &Detail::HookCbtCreateWindow, nullptr, ptc->dwTid);
    return ptc->hhkCbtCreate;
}

// 如果钩子在调用函数前仍未卸载，返回true
inline bool TcPostCreateWindow() noexcept
{
    const auto ptc = TcCurrent();
    if (!ptc->hhkCbtCreate)
        return false;
    UnhookWindowsHookEx(ptc->hhkCbtCreate);
    ptc->hhkCbtCreate = nullptr;
    return true;
}

/// <summary>
/// 过滤消息。
/// 若使用了任何ECK窗口对象，则必须在翻译按键和派发消息之前调用此函数
/// </summary>
/// <param name="Msg">即将处理的消息</param>
/// <returns>若返回值为TRUE，则不应继续处理消息；否则应正常进行剩余步骤</returns>
bool PreTranslateMessage(const MSG& Msg) noexcept;

// 提供对**主窗口**WM_SETTINGCHANGE深浅色切换的默认处理
inline bool TcUpdateImmersiveColor(
    HWND hWnd, WPARAM wParam, LPARAM lParam,
    bool bRefreshUxColorMode = false) noexcept
{
    if (IsImmersiveColorChangeMessage(lParam))
    {
        const auto ptc = TcCurrent();
        if (bRefreshUxColorMode)
            RefreshImmersiveColorStuff();
        const auto bDark = !!ShouldAppsUseDarkMode();
        if (ptc->bAppDarkMode != bDark)
        {
            ptc->UpdateDefaultColor();
            ptc->TwmEnableNcDarkMode(bDark);
            BroadcastChildrenMessage(hWnd, WM_SETTINGCHANGE, wParam, lParam);
            ptc->TwmBroadcastThemeChanged();
        }
        return true;
    }
    return false;
}

// 提供对主窗口WM_SYSCOLORCHANGE的默认处理。
// 函数更新当前线程上下文的默认颜色，然后向子窗口广播本消息
EckInline void TcUpdateSystemColor(HWND hWnd, WPARAM wParam, LPARAM lParam) noexcept
{
    TcCurrent()->UpdateDefaultColor();
    BroadcastChildrenMessage(hWnd, WM_SYSCOLORCHANGE, wParam, lParam);
}

/// <summary>
/// 使用当前线程上下文的颜色处理控件着色
/// </summary>
/// <param name="bHandled">是否已处理</param>
/// <param name="uMsg、wParam、lParam">消息信息</param>
/// <param name="bColorDisableEdit">着色禁用的编辑框</param>
/// <param name="crBack">背景色</param>
/// <param name="crText">文本色</param>
/// <returns>LRESULT</returns>
inline LRESULT TcColorControl(
    _Out_ bool& bHandled,
    UINT uMsg,
    WPARAM wParam,
    LPARAM lParam,
    bool bColorDisableEdit = true,
    COLORREF crBack = CLR_DEFAULT,
    COLORREF crText = CLR_DEFAULT) noexcept
{
    const auto hWnd = (HWND)lParam;
    const auto hDC = (HDC)wParam;
    switch (uMsg)
    {
    case WM_CTLCOLORSTATIC:
        if (!bColorDisableEdit)
        {
            WCHAR szCls[ARRAYSIZE(WC_EDITW) + 1];
            if (GetClassNameW(hWnd, EckArgArray(szCls)) &&
                TcsEqualI(szCls, WC_EDITW))
                break;
        }
        [[fallthrough]];
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    {
        bHandled = true;
        const auto* const ptc = TcCurrent();
        SetTextColor(hDC, (crText != CLR_DEFAULT) ? crText : ptc->crText);
        SetBkColor(hDC, (crBack != CLR_DEFAULT) ? crBack : ptc->crBack);
        SetDCBrushColor(hDC, (crBack != CLR_DEFAULT) ? crBack : ptc->crBack);
        return (LRESULT)GetStockObject(DC_BRUSH);
    }
    break;
    }
    bHandled = false;
    return 0;
}
ECK_NAMESPACE_END