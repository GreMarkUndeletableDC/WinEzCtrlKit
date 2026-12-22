#include "pch.h"

#include "CApp.h"
#include "CWindowMain.h"

#include "eck\AutoLink.h"

int APIENTRY wWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance,
    _In_ PWSTR pszCmdLine, _In_ int nCmdShow)
{
    _CrtSetDbgFlag(_CrtSetDbgFlag(_CRTDBG_REPORT_FLAG) | _CRTDBG_LEAK_CHECK_DF);
    const auto hr = CoInitialize(nullptr);
    if (FAILED(hr))
    {
        EckDbgPrintFormatMessage(hr);
        MessageBoxW(
            nullptr,
            eck::Format(L"CoInitialize failed: 0x%08X", hr).Data(),
            L"",
            MB_ICONERROR);
        return 0;
    }

    UINT uErr;
    const auto eInitRet = eck::Initialize(hInstance, nullptr, &uErr);
    if (eInitRet != eck::Result::Ok)
    {
        EckDbgPrintFormatMessage(uErr);
        MessageBoxW(
            nullptr,
            eck::Format(L"Initialize failed: %d(0x%08X)", (int)eInitRet, uErr).Data(),
            L"",
            MB_ICONERROR);
        return 0;
    }

    const auto hrDComp = eck::TcCurrent()->CreateDCompositionDevice();
    if (FAILED(hrDComp))
    {
        EckDbgPrintFormatMessage(hrDComp);
        MessageBoxW(
            nullptr,
            eck::Format(L"CreateDCompositionDevice failed: 0x%08X", hrDComp).Data(),
            L"",
            MB_ICONERROR);
        eck::TcUninitialize();
        eck::Uninitialize();
        CoUninitialize();
        return 0;
    }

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