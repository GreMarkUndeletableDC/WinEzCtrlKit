#include "pch.h"

#include "CApp.h"
#include "CWindowMain.h"

#include "eck\AutoLink.h"

int APIENTRY wWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance,
    _In_ PWSTR pszCmdLine, _In_ int nCmdShow)
{
    _CrtSetDbgFlag(_CrtSetDbgFlag(_CRTDBG_REPORT_FLAG) | _CRTDBG_LEAK_CHECK_DF);
    HRESULT hr;
    hr = CoInitialize(nullptr);
    EckCheckHResult(hr, L"CoInitialize failed", hr);
    //hr = RoInitialize(RO_INIT_SINGLETHREADED);
    //EckCheckHResult(hr, L"RoInitialize failed", hr);

    UINT uErr;
    const auto r = eck::Initialize(hInstance, nullptr, &uErr);
    EckCheckBool(r == eck::Result::Ok, L"eck::Initialize failed", (UINT)r, uErr);

    const auto ptc = eck::TcCurrent();
    //hr = ptc->InitializeDispatcherQueue();
    //EckCheckHResult(hr, L"ThreadContext::InitializeDispatcherQueue failed", hr);
    //hr = ptc->CreateDCompositionCompositor();
    //EckCheckHResult(hr, L"ThreadContext::CreateDCompositionCompositor failed", hr);
    hr = ptc->CreateDCompositionDevice();
    EckCheckHResult(hr, L"ThreadContext::CreateDCompositionDevice failed", hr);

    App = new CApp{};

    const auto pWnd = new CWindowMain{};
    const auto hMon = eck::GetOwnerMonitor(nullptr);
    const auto iDpi = eck::GetMonitorDpi(hMon);
    auto size = SIZE{ 640,480 };
    DpiScale(size, iDpi);
    const auto pt = eck::CalculateCenterWindowPosition(nullptr, size.cx, size.cy, false);
    pWnd->SetUserDpi(iDpi);
    pWnd->RdSetPresentMode(Dui::PresentMode::DCompositionSurface);
    pWnd->Create(L"示例Win32程序", WS_OVERLAPPEDWINDOW, 0,
        pt.x, pt.y, size.cx, size.cy, nullptr, 0);
    pWnd->Show(nCmdShow);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0))
    {
        if (!eck::PreTranslateMessage(msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    delete pWnd;
    delete App;
    eck::TcUninitialize();
    eck::Uninitialize();
    CoUninitialize();
    return (int)msg.wParam;
}