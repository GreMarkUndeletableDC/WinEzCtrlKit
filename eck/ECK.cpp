#if ECK_OPT_MYDBG
#include "PchInclude.h"
#endif// ECK_OPT_MYDBG

// For Private API

FSetWindowCompositionAttribute  pfnSetWindowCompositionAttribute{};
FGetWindowCompositionAttribute  pfnGetWindowCompositionAttribute{};

#if !ECK_OPT_NO_DARKMODE
FAllowDarkModeForWindow         pfnAllowDarkModeForWindow{};
FAllowDarkModeForApp            pfnAllowDarkModeForApp{};
FIsDarkModeAllowedForWindow     pfnIsDarkModeAllowedForWindow{};
FShouldAppsUseDarkMode          pfnShouldAppsUseDarkMode{};
FFlushMenuThemes                pfnFlushMenuThemes{};
FRefreshImmersiveColorPolicyState       pfnRefreshImmersiveColorPolicyState{};
FGetIsImmersiveColorUsingHighContrast   pfnGetIsImmersiveColorUsingHighContrast{};

FShouldSystemUseDarkMode        pfnShouldSystemUseDarkMode{};
FSetPreferredAppMode            pfnSetPreferredAppMode{};
FIsDarkModeAllowedForApp        pfnIsDarkModeAllowedForApp{};
#endif// !ECK_OPT_NO_DARKMODE

FOpenNcThemeData                pfnOpenNcThemeData{};

#ifndef _WIN64
FNtWow64WriteVirtualMemory64    pfnNtWow64WriteVirtualMemory64{};
FNtWow64ReadVirtualMemory64     pfnNtWow64ReadVirtualMemory64{};
FNtWow64QueryVirtualMemory64    pfnNtWow64QueryVirtualMemory64{};
FNtWow64QueryInformationProcess64 pfnNtWow64QueryInformationProcess64{};
#endif

ECK_NAMESPACE_BEGIN
void InitializePrivateApi() noexcept
{
    const auto hModUser32 = LoadLibraryW(L"User32.dll");
    EckAssert(hModUser32);
    pfnSetWindowCompositionAttribute = (FSetWindowCompositionAttribute)
        GetProcAddress(hModUser32, "SetWindowCompositionAttribute");
    pfnGetWindowCompositionAttribute = (FGetWindowCompositionAttribute)
        GetProcAddress(hModUser32, "GetWindowCompositionAttribute");
    FreeLibrary(hModUser32);

    const auto hModUx = LoadLibraryW(L"UxTheme.dll");
    EckAssert(hModUx);
    pfnOpenNcThemeData = (FOpenNcThemeData)
        GetProcAddress(hModUx, MAKEINTRESOURCEA(49));

#if !ECK_OPT_NO_DARKMODE
    if (g_NtVersion.uMajor >= 10 && g_NtVersion.uBuild >= WINVER_1809)
    {
        if (g_NtVersion.uBuild > WINVER_1903)
        {
            pfnShouldSystemUseDarkMode = (FShouldSystemUseDarkMode)
                GetProcAddress(hModUx, MAKEINTRESOURCEA(138));
            pfnIsDarkModeAllowedForApp = (FIsDarkModeAllowedForApp)
                GetProcAddress(hModUx, MAKEINTRESOURCEA(139));
            pfnSetPreferredAppMode = (FSetPreferredAppMode)
                GetProcAddress(hModUx, MAKEINTRESOURCEA(135));
        }
        else
        {
            pfnAllowDarkModeForApp = (FAllowDarkModeForApp)
                GetProcAddress(hModUx, MAKEINTRESOURCEA(135));
        }
        pfnAllowDarkModeForWindow = (FAllowDarkModeForWindow)
            GetProcAddress(hModUx, MAKEINTRESOURCEA(133));
        pfnIsDarkModeAllowedForWindow = (FIsDarkModeAllowedForWindow)
            GetProcAddress(hModUx, MAKEINTRESOURCEA(137));
        pfnShouldAppsUseDarkMode = (FShouldAppsUseDarkMode)
            GetProcAddress(hModUx, MAKEINTRESOURCEA(132));
        pfnFlushMenuThemes = (FFlushMenuThemes)
            GetProcAddress(hModUx, MAKEINTRESOURCEA(136));
        pfnRefreshImmersiveColorPolicyState = (FRefreshImmersiveColorPolicyState)
            GetProcAddress(hModUx, MAKEINTRESOURCEA(104));
        pfnGetIsImmersiveColorUsingHighContrast = (FGetIsImmersiveColorUsingHighContrast)
            GetProcAddress(hModUx, MAKEINTRESOURCEA(106));
    }
#endif// !ECK_OPT_NO_DARKMODE
    FreeLibrary(hModUx);

#ifndef _WIN64
    const auto hModNtdll = GetModuleHandleW(L"ntdll.dll");
    EckAssert(hModNtdll);
    pfnNtWow64WriteVirtualMemory64 = (FNtWow64WriteVirtualMemory64)
        GetProcAddress(hModNtdll, "NtWow64WriteVirtualMemory64");
    pfnNtWow64ReadVirtualMemory64 = (FNtWow64ReadVirtualMemory64)
        GetProcAddress(hModNtdll, "NtWow64ReadVirtualMemory64");
    pfnNtWow64QueryVirtualMemory64 = (FNtWow64QueryVirtualMemory64)
        GetProcAddress(hModNtdll, "NtWow64QueryVirtualMemory64");
    pfnNtWow64QueryInformationProcess64 = (FNtWow64QueryInformationProcess64)
        GetProcAddress(hModNtdll, "NtWow64QueryInformationProcess64");
#endif
}

// For program

HINSTANCE   g_hInstance{};
CStringW    g_rsRunningDir{};
DWORD       g_dwTlsSlot{};
NTVER       g_NtVersion{};

HMODULE     g_hModCommonControl{};

#if !ECK_OPT_NO_GDIPLUS
// For GdiPlus
ULONG_PTR   g_uGpToken{};
#endif // !ECK_OPT_NO_GDIPLUS

// For DirectX

IWICImagingFactory* g_pWicFactory{};

#if !ECK_OPT_NO_DWRITE
IDWriteFactory* g_pDwFactory{};
#if ECK_OPT_DWRITE_V1
IDWriteFactory1* g_pDwFactory1{};
#endif
#if ECK_OPT_DWRITE_V2
IDWriteFactory2* g_pDwFactory2{};
#endif
#endif // !ECK_OPT_NO_DWRITE

#if !ECK_OPT_NO_D3D
#if !ECK_OPT_NO_D2D
ID2D1Factory1* g_pD2DFactory{};
#if ECK_OPT_D2D_V1_2
ID2D1Factory2* g_pD2DFactory2{};
#endif // ECK_OPT_D2D_V1_2
ID2D1Device* g_pD2DDevice{};
#endif // !ECK_OPT_NO_D2D
ID3D11Device* g_pD3D11Device{};
IDXGIDevice1* g_pDxgiDevice{};
IDXGIFactory2* g_pDxgiFactory{};
#ifdef _DEBUG
IDXGIDebug* g_pDxgiDebug{};
#endif
#if !ECK_OPT_NO_DCOMP
IDCompositionDevice* g_pDCompositionDevice{};
#endif
#endif // !ECK_OPT_NO_D3D

// For Text Services

void* g_pfnCreateTextServices{};
void* g_pfnShutdownTextServices{};
void* g_pfnCreateTextServices20{};
void* g_pfnShutdownTextServices20{};

FRtlGetNtSystemRoot g_pfnRtlGetNtSystemRoot{};

#if ECK_OPT_DYN_NF
FGetDpiForWindow g_pfnGetDpiForWindow{};
FGetDpiForMonitor g_pfnGetDpiForMonitor{};
FGetDpiForSystem g_pfnGetDpiForSystem{};
FAdjustWindowRectExForDpi g_pfnAdjustWindowRectExForDpi;
FSystemParametersInfoForDpi g_pfnSystemParametersInfoForDpi;
FGetSystemMetricsForDpi g_pfnGetSystemMetricsForDpi;

void InitializeNewApi() noexcept
{
    const auto hModUser32 = LoadLibraryW(L"user32.dll");
    if (hModUser32)
    {
        g_pfnGetDpiForWindow = (FGetDpiForWindow)
            GetProcAddress(hModUser32, "GetDpiForWindow");
        g_pfnGetDpiForSystem = (FGetDpiForSystem)
            GetProcAddress(hModUser32, "GetDpiForSystem");
        g_pfnAdjustWindowRectExForDpi = (FAdjustWindowRectExForDpi)
            GetProcAddress(hModUser32, "AdjustWindowRectExForDpi");
        g_pfnSystemParametersInfoForDpi = (FSystemParametersInfoForDpi)
            GetProcAddress(hModUser32, "SystemParametersInfoForDpi");
        g_pfnGetSystemMetricsForDpi = (FGetSystemMetricsForDpi)
            GetProcAddress(hModUser32, "GetSystemMetricsForDpi");
    }
    const auto hModShCore = LoadLibraryW(L"Shcore.dll");
    if (hModShCore)
    {
        g_pfnGetDpiForMonitor = (FGetDpiForMonitor)
            GetProcAddress(hModShCore, "GetDpiForMonitor");
    }
}
#endif// ECK_OPT_DYN_NF

const CStringW& GetRunningPath() noexcept { return g_rsRunningDir; }

#pragma region ScrollBarHook
#if ECK_INCLUDE_SB_HOOK
using FSetScrollInfo = int(WINAPI*)(HWND, int, const SCROLLINFO*, BOOL);
using FGetScrollInfo = BOOL(WINAPI*)(HWND, int, SCROLLINFO*);
using FShowScrollBar = BOOL(WINAPI*)(HWND, int, BOOL);

static FSetScrollInfo s_pfnSetScrollInfo{ SetScrollInfo };
static FGetScrollInfo s_pfnGetScrollInfo{ GetScrollInfo };
static FShowScrollBar s_pfnShowScrollBar{ ShowScrollBar };

static int WINAPI NewSetScrollInfo(HWND hWnd, int nBar, const SCROLLINFO* psi, BOOL bRedraw)
{
    const auto pThis = (CScrollBarHook*)GetPropW(hWnd, PROP_SBHOOK);
    if (pThis)
        return pThis->HkSetScrollInfo(hWnd, nBar, psi, bRedraw);
    return s_pfnSetScrollInfo(hWnd, nBar, psi, bRedraw);
}
static BOOL WINAPI NewGetScrollInfo(HWND hWnd, int nBar, SCROLLINFO* psi)
{
    const auto pThis = (CScrollBarHook*)GetPropW(hWnd, PROP_SBHOOK);
    if (pThis)
        return pThis->HkGetScrollInfo(hWnd, nBar, psi);
    return s_pfnGetScrollInfo(hWnd, nBar, psi);
}
static BOOL WINAPI NewShowScrollBar(HWND hWnd, int nBar, BOOL bShow)
{
    const auto pThis = (CScrollBarHook*)GetPropW(hWnd, PROP_SBHOOK);
    if (pThis)
        return pThis->HkShowScrollBar(hWnd, nBar, bShow);
    return s_pfnShowScrollBar(hWnd, nBar, bShow);
}
#endif// ECK_INCLUDE_SB_HOOK
#pragma endregion ScrollBarHook

void UxfInitialize() noexcept;

#pragma region Initialize
Result Initialize(
    HINSTANCE hInstance,
    _In_opt_ const INITPARAM* pip,
    _Out_opt_ UINT* puErrCode) noexcept
{
    EckAssert(!g_hInstance && !g_dwTlsSlot);
    UINT uTemp;
    HRESULT hr;
    if (!puErrCode)
        puErrCode = &uTemp;
    INITPARAM ip{};
    if (!pip)
        pip = &ip;
    *puErrCode = 0;

    g_hInstance = hInstance;
    RtlGetNtVersionNumbers(&g_NtVersion.uMajor, &g_NtVersion.uMinor, &g_NtVersion.uBuild);
    InitializePrivateApi();
#if ECK_OPT_DYN_NF
    InitializeNewApi();
#endif// ECK_OPT_DYN_NF
    g_pfnRtlGetNtSystemRoot = (FRtlGetNtSystemRoot)GetProcAddress(
        GetModuleHandleW(L"ntdll.dll"), "RtlGetNtSystemRoot");
    g_hModCommonControl = GetModuleHandleW(L"comctl32.dll");

    g_dwTlsSlot = TlsAlloc();

    // -- 运行目录
    GetModuleFile(NtCurrentImageBase(), g_rsRunningDir);
    g_rsRunningDir.PazRemoveFileName();
    // --
    if (!(pip->uFlags & EIF_NO_UI_THREAD))
        TcInitialize();
    // -- 注册窗口类
    WNDCLASSW wc{};
    wc.style = CS_STDWND;
    wc.hInstance = g_hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);

    wc.lpfnWndProc = DefWindowProcW;
    wc.cbWndExtra = sizeof(void*);
    wc.lpszClassName = WCN_DUMMY;
    if (!RegisterClassW(&wc))
    {
        *puErrCode = NaGetLastError();
        return Result::RegisterWindowClassFailed;
    }
    wc.lpfnWndProc = DefDlgProcW;
    wc.cbWndExtra = DLGWINDOWEXTRA;
    wc.lpszClassName = WCN_DIALOG;
    if (!RegisterClassW(&wc))
    {
        *puErrCode = NaGetLastError();
        return Result::RegisterWindowClassFailed;
    }

#if !ECK_OPT_NO_GDIPLUS
    // GDI+
    if (!(pip->uFlags & EIF_NO_GDIPLUS))
    {
        GdiplusStartupInput gpsi{};
        const auto gps = GdiplusStartup(&g_uGpToken, &gpsi, nullptr);
        if (gps != Gdiplus::Ok)
        {
            *puErrCode = gps;
            return Result::StartupGdiplusFailed;
        }
    }
#endif// !ECK_OPT_NO_GDIPLUS

#if !ECK_OPT_NO_D3D
    // -- D3D
    if (!(pip->uFlags & EIF_NO_D3D))
    {
        // D3D设备
        hr = D3D11CreateDevice(
            nullptr,
            D3D_DRIVER_TYPE_HARDWARE,
            nullptr,
            pip->uD3DCreateFlags,
            pip->pD3DFeatureLevel,
            pip->cD3DFeatureLevel,
            D3D11_SDK_VERSION,
            &g_pD3D11Device,
            nullptr,
            nullptr);
        if (FAILED(hr))
        {
            *puErrCode = hr;
            EckDbgPrintFormatMessage(hr);
            return Result::CreateD3DDeviceFailed;
        }
        // DXGI设备
        hr = g_pD3D11Device->QueryInterface(&g_pDxgiDevice);
        if (FAILED(hr))
        {
            *puErrCode = hr;
            EckDbgPrintFormatMessage(hr);
            return Result::CreateDxgiDeviceFailed;
        }
        // DXGI工厂
        ComPtr<IDXGIAdapter> pDxgiAdapter;
        g_pDxgiDevice->GetAdapter(&pDxgiAdapter);
        pDxgiAdapter->GetParent(IID_PPV_ARGS(&g_pDxgiFactory));
        // DXGI调试
#ifdef _DEBUG
        const auto hModDxgiDbg = GetModuleHandleW(L"dxgidebug.dll");
        if (hModDxgiDbg)
        {
            using FDXGIGetDebugInterface = HRESULT(WINAPI*)(REFIID, void**);
            const auto pfnDXGIGetDebugInterface =
                (FDXGIGetDebugInterface)GetProcAddress(hModDxgiDbg,
                    "DXGIGetDebugInterface");
            if (pfnDXGIGetDebugInterface)
                pfnDXGIGetDebugInterface(IID_PPV_ARGS(&g_pDxgiDebug));
        }
#endif // _DEBUG
    }
    // -- D2D
#if !ECK_OPT_NO_D2D
    if (!(pip->uFlags & (EIF_NO_D3D | EIF_NO_D2D)))
    {
        // D2D工厂
#ifdef _DEBUG
        D2D1_FACTORY_OPTIONS FactoryOptions{};
        FactoryOptions.debugLevel = D2D1_DEBUG_LEVEL_INFORMATION;
        hr = D2D1CreateFactory(pip->uD2DFactoryType,
            __uuidof(ID2D1Factory1), &FactoryOptions, (void**)&g_pD2DFactory);
#else
        hr = D2D1CreateFactory(pip->uD2DFactoryType, IID_PPV_ARGS(&g_pD2DFactory));
#endif // _DEBUG
        if (FAILED(hr))
        {
            *puErrCode = hr;
            EckDbgPrintFormatMessage(hr);
            return Result::CreateD2DFactoryFailed;
        }
        // D2D设备
        hr = g_pD2DFactory->CreateDevice(g_pDxgiDevice, &g_pD2DDevice);
        if (FAILED(hr))
        {
            *puErrCode = hr;
            EckDbgPrintFormatMessage(hr);
            return Result::CreateD2DDeviceFailed;
        }
#if ECK_OPT_D2D_V1_2
        g_pD2DFactory->QueryInterface(&g_pD2DFactory2);
#endif // ECK_OPT_D2D_V1_2
    }
#endif // !ECK_OPT_NO_D2D
    // -- DComposition
#if !ECK_OPT_NO_DCOMP
    if (!(pip->uFlags & (EIF_NO_D3D | EIF_NO_DCOMP)))
    {
        const auto hModDComp = LoadLibraryW(L"dcomp.dll");
        if (!hModDComp)
        {
            *puErrCode = NaGetLastError();
            EckDbgPrintFormatMessage(*puErrCode);
            return Result::CreateDCompositionDeviceFailed;
        }
        using FCreateDCompositionDevice = HRESULT(WINAPI*)(IDXGIDevice*, REFIID, void**);
        using FCreateDCompositionDevice2 = HRESULT(WINAPI*)(IUnknown*, REFIID, void**);
        const auto pfn = (FCreateDCompositionDevice)
            GetProcAddress(hModDComp, "DCompositionCreateDevice");
        const auto pfn2 = (FCreateDCompositionDevice2)
            GetProcAddress(hModDComp, "DCompositionCreateDevice2");
        hr = E_NOTIMPL;
        if (pfn2)
        {
#if !ECK_OPT_NO_D2D
            if (g_pD2DDevice)
                hr = pfn2(g_pD2DDevice, IID_PPV_ARGS(&g_pDCompositionDevice));
            else
#endif // !ECK_OPT_NO_D2D
                hr = pfn2(g_pDxgiDevice, IID_PPV_ARGS(&g_pDCompositionDevice));
        }
        if (FAILED(hr) && pfn)
            hr = pfn(g_pDxgiDevice, IID_PPV_ARGS(&g_pDCompositionDevice));
        if (FAILED(hr))
        {
            *puErrCode = hr;
            EckDbgPrintFormatMessage(hr);
            return Result::CreateDCompositionDeviceFailed;
        }
    }
#endif // !ECK_OPT_NO_DCOMP
#endif// !ECK_OPT_NO_D3D

#if !ECK_OPT_NO_DWRITE
    // DWrite工厂
    if (!(pip->uFlags & EIF_NO_DWRITE))
    {
        hr = DWriteCreateFactory(pip->uDWriteFactoryType,
            __uuidof(IDWriteFactory), (IUnknown**)&g_pDwFactory);
        if (FAILED(hr))
        {
            *puErrCode = hr;
            EckDbgPrintFormatMessage(hr);
            return Result::CreateDWriteFactoryFailed;
        }
#if ECK_OPT_DWRITE_V1
        g_pDwFactory->QueryInterface(&g_pDwFactory1);
#endif
#if ECK_OPT_DWRITE_V2
        g_pDwFactory->QueryInterface(&g_pDwFactory2);
#endif
    }
#endif// !ECK_OPT_NO_DWRITE

    // WIC工厂
    if (!(pip->uFlags & EIF_NO_WIC))
    {
        hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr,
            CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&g_pWicFactory));
        if (FAILED(hr))
        {
            *puErrCode = hr;
            EckDbgPrintFormatMessage(hr);
            return Result::CreateWicFactoryFailed;
        }
    }

#if !ECK_OPT_NO_DARKMODE
    if (!(pip->uFlags & EIF_NO_DARKMODE) &&
        g_NtVersion.uMajor >= 10 && g_NtVersion.uBuild >= WINVER_1809)
        UxfInitialize();
#endif// !ECK_OPT_NO_DARKMODE

#if ECK_INCLUDE_SB_HOOK
    DetourTransactionBegin();
    DetourAttach(&s_pfnSetScrollInfo, NewSetScrollInfo);
    DetourAttach(&s_pfnGetScrollInfo, NewGetScrollInfo);
    DetourAttach(&s_pfnShowScrollBar, NewShowScrollBar);
    DetourTransactionCommit();
#endif // ECK_INCLUDE_SB_HOOK
    return Result::Ok;
}

void Uninitialize() noexcept
{
    if (g_dwTlsSlot)
    {
        TlsFree(g_dwTlsSlot);
        g_dwTlsSlot = 0;
    }
#if !ECK_OPT_NO_GDIPLUS
    if (g_uGpToken)
    {
        GdiplusShutdown(g_uGpToken);
        g_uGpToken = 0u;
    }
#endif // !ECK_OPT_NO_GDIPLUS
    g_hInstance = nullptr;
    g_rsRunningDir.Clear();
    SafeReleaseAssert0(g_pWicFactory);

#if !ECK_OPT_NO_DWRITE
    SafeRelease(g_pDwFactory);
#if ECK_OPT_DWRITE_V1
    SafeRelease(g_pDwFactory1);
#endif
#if ECK_OPT_DWRITE_V2
    SafeRelease(g_pDwFactory2);
#endif
#endif // !ECK_OPT_NO_DWRITE

#if !ECK_OPT_NO_D3D

#if !ECK_OPT_NO_DCOMP
    SafeRelease(g_pDCompositionDevice);
#endif // !ECK_OPT_NO_DCOMP

#if !ECK_OPT_NO_D2D
#if ECK_OPT_D2D_V1_2
    SafeRelease(g_pD2DFactory2);
#endif // ECK_OPT_D2D_V1_2
    SafeRelease(g_pD2DFactory);
    SafeRelease(g_pD2DDevice);
#endif // !ECK_OPT_NO_D2D

    SafeRelease(g_pD3D11Device);
    SafeRelease(g_pDxgiDevice);
    SafeRelease(g_pDxgiFactory);

#ifdef _DEBUG
    if (g_pDxgiDebug)
    {
        g_pDxgiDebug->ReportLiveObjects(
            DXGI_DEBUG_ALL, DXGI_DEBUG_RLO_ALL);
    }
    SafeRelease(g_pDxgiDebug);
#endif // _DEBUG
#endif // !ECK_OPT_NO_D3D
}
#pragma endregion Initialize

#pragma region Thread
DWORD TcTlsSlot() noexcept { return g_dwTlsSlot; }

LRESULT CALLBACK Detail::HookCbtCreateWindow(int iCode, WPARAM wParam, LPARAM lParam) noexcept
{
    const auto ptc = TcCurrent();
    if (iCode == HCBT_CREATEWND)
    {
        const auto hWnd = (HWND)wParam;
        const auto pcw = (CBT_CREATEWNDW*)lParam;
        ptc->pCurrWnd->OnCbtCreateWindow(hWnd, pcw);
        ptc->WmAdd(hWnd, ptc->pCurrWnd, !(pcw->lpcs->style & WS_CHILD));
        if (ptc->pfnWndCreatingProc)
            ptc->pfnWndCreatingProc(hWnd, pcw, ptc);
        TcPostCreateWindow();
    }
    return CallNextHookEx(ptc->hhkCbtCreate, iCode, wParam, lParam);
}

bool PreTranslateMessage(const MSG& Msg) noexcept
{
    HWND hWnd = Msg.hwnd;
    CWindow* pWnd;
    const auto ptc = TcCurrent();
    ptc->DoCallback();

    while (hWnd)
    {
        pWnd = ptc->WmAt(hWnd);
        if (pWnd && pWnd->PreTranslateMessage(Msg))
            return true;
        hWnd = GetParent(hWnd);
    }
    return false;
}
#pragma endregion Thread

#pragma region Dbg
#ifdef _DEBUG
void DbgPrintFormat(_Printf_format_string_ PCWSTR pszFormat, ...) noexcept
{
    va_list vl;
    va_start(vl, pszFormat);
    CStringW rs{};
    rs.FormatV(pszFormat, vl);
    DbgPrint(rs);
    va_end(vl);
}
void DbgPrintFormat(_Printf_format_string_ PCSTR pszFormat, ...) noexcept
{
    va_list vl;
    va_start(vl, pszFormat);
    CStringA rs{};
    rs.FormatV(pszFormat, vl);
    DbgPrint(rs);
    va_end(vl);
}

void DbgPrintWithLocation(PCWSTR pszFile, PCWSTR pszFunc, int iLine, PCWSTR pszMsg) noexcept
{
    DbgPrint(Format(L"%s(%u) -> %s\n%s\n", pszFile, iLine, pszFunc, pszMsg));
}

void Assert(PCWSTR pszMsg, PCWSTR pszFile, PCWSTR pszLine) noexcept
{
    TASKDIALOGCONFIG tdc{ sizeof(TASKDIALOGCONFIG) };
    tdc.pszMainInstruction = L"断言失败！";
    tdc.pszMainIcon = TD_ERROR_ICON;

    constexpr TASKDIALOG_BUTTON Btns[]
    {
        { 100,L"终止程序" },
        { 101,L"调试程序" },
        { 102,L"继续运行" },
    };
    tdc.pButtons = Btns;
    tdc.cButtons = ARRAYSIZE(Btns);
    tdc.nDefaultButton = 101;
    const auto rsContent = Format(L"程序位置：%s\n\n源文件：%s\n\n行号：%s\n\n测试表达式：%s",
        g_rsRunningDir.Data(), pszFile, pszLine, pszMsg);
    tdc.pszContent = rsContent.Data();
    tdc.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_USE_COMMAND_LINKS;

    int nBtn, Dummy;
    TaskDialogIndirect(&tdc, &nBtn, &Dummy, &Dummy);

    switch (nBtn)
    {
    case 100:
        ExitProcess(0);
        return;
    case 101:
        DebugBreak();
        return;
    case 102:
        return;
    }
}
#endif // _DEBUG
#pragma endregion Dbg
ECK_NAMESPACE_END

#if ECK_INCLUDE_KW_TESS
#include "..\ThirdPartyLibrary\MilTessellator\GeometryTessellator.h"
#include "..\ThirdPartyLibrary\SkiaTessellator\GrAATriangulator.h"

ECK_NAMESPACE_BEGIN
ECK_KW2D_NAMESPACE_BEGIN
HRESULT TessellateGeometry(
    _In_ ITessellationHost* pHost,
    TessellationMode eMode) noexcept
{
    if (eMode == TessellationMode::SkiaAliased ||
        eMode == TessellationMode::SkiaAntiAlias)
    {
        if (eMode == TessellationMode::SkiaAntiAlias)
            (void)Detail::SkiaTessellator::GrAATriangulator::PathToAATriangles(pHost);
        else
        {
            bool bLinear{};
            (void)Detail::SkiaTessellator::GrTriangulator::PathToTriangles(pHost, &bLinear);
        }
        return S_OK;
    }
    return Detail::MilTessellator::TessellateGeometry(pHost, eMode);
}
ECK_KW2D_NAMESPACE_END
ECK_NAMESPACE_END
#endif // ECK_INCLUDE_KW_TESS

#include "ECK_UxFix.cpp"