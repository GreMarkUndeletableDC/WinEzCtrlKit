#pragma once
#include "ThreadContext.h"
#include "CEasyD2D.h"
#include "CWaitableObject.h"

ECK_NAMESPACE_BEGIN
ECK_DUI_NAMESPACE_BEGIN
enum class PresentMode : BYTE
{
    BitBlitSwapChain,
    FlipSwapChain,
    WindowRenderTarget,
    UpdateLayeredWindow,
    DCompositionSurface,
    DCompositionVisual,
    DCompositionSwapChain,
    UiCompositionSurface,
    UiCompositionVisual,
    UiCompositionSwapChain,
};

// 提供图形堆栈的生命周期管理
class CRenderContext
{
private:
    CEasyD2D m_D2D{};
    CWaitableObject m_EventSwapChain{};
    ComPtr<ID2D1HwndRenderTarget> m_pWindowRenderTarget{};
    ComPtr<ID2D1GdiInteropRenderTarget> m_pGdiInterop{};

#if ECK_OPT_DCOMP
    ComPtr<IDCompositionTarget> m_pDcTarget{};
    ComPtr<IDCompositionVisual> m_pDcVisual{};
    ComPtr<IDCompositionSurface> m_pDcSurface{};
#endif // ECK_OPT_DCOMP

#if ECK_OPT_DCOMP_WIN10
    ComPtr<wuc::Desktop::IDesktopWindowTarget> m_pUcDesktopTarget{};
    ComPtr<wuc::ISpriteVisual> m_pUcVisual{};
    ComPtr<wuc::ICompositionDrawingSurfaceInterop> m_pUcDrawingSurface{};
#endif // ECK_OPT_DCOMP_WIN10

    PresentMode m_ePresentMode{ PresentMode::FlipSwapChain };
    BYTE m_cFlipBuffer{ 2 };

    static HRESULT CreateGdiInteropBitmap(
        CEasyD2D& D2D,
        UINT cx, UINT cy, float fDpi) noexcept
    {
        const D2D1_BITMAP_PROPERTIES1 Prop
        {
            { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED },
            fDpi, fDpi,
            EZD2D_PARAM::DefaultBitmapOptions | D2D1_BITMAP_OPTIONS_GDI_COMPATIBLE,
        };

        const auto hr = D2D.GetDC()->CreateBitmap(
            { cx, cy },
            nullptr, 0, Prop,
            D2D.GetBitmap().AtClear());
        if (FAILED(hr))
            return hr;
        D2D.GetDC()->SetTarget(D2D.GetBitmap().Get());
        return S_OK;
    }

#if ECK_OPT_DCOMP
    static HRESULT DcpCreateSurface(
        const ThreadContext* ptc,
        UINT cx, UINT cy,
        ComPtr<IDCompositionSurface>& pSurface) noexcept
    {
        return ptc->pDCompositionDevice->CreateSurface(
            cx, cy,
            DXGI_FORMAT_B8G8R8A8_UNORM,
            DXGI_ALPHA_MODE_PREMULTIPLIED,
            &pSurface);
    }

    static HRESULT DcpInitializeVisual(
        const ThreadContext* ptc,
        const ComPtr<IDCompositionVisual>& pVisual,
        const ComPtr<IDCompositionTarget>& pTarget,
        IUnknown* pSurface) noexcept
    {
        HRESULT hr;
        hr = pVisual->SetContent(pSurface);
        if (FAILED(hr))
            return hr;
        hr = pTarget->SetRoot(pVisual.Get());
        if (FAILED(hr))
            return hr;
        hr = ptc->pDCompositionDevice->Commit();
        if (FAILED(hr))
            return hr;
        return S_OK;
    }
#endif // ECK_OPT_DCOMP

#if ECK_OPT_DCOMP_WIN10
    static HRESULT UcpCreateSurface(
        const ThreadContext* ptc,
        UINT cx, UINT cy,
        ComPtr<wuc::ICompositionDrawingSurfaceInterop>& pSurfaceInterop,
        ComPtr<wuc::ICompositionBrush>& pBrush) noexcept
    {
        HRESULT hr;
        ComPtr<wuc::ICompositionDrawingSurface> pDrawingSurface;
        hr = ptc->pCompositionGraphicsDevice->CreateDrawingSurface(
            { (float)cx, (float)cy },
            ABI::Windows::Graphics::DirectX::DirectXPixelFormat_B8G8R8A8UIntNormalized,
            ABI::Windows::Graphics::DirectX::DirectXAlphaMode_Premultiplied,
            &pDrawingSurface);
        if (FAILED(hr))
            return hr;

        ComPtr<wuc::ICompositionSurfaceBrush> pSurfaceBrush;
        hr = ptc->pCompositor->CreateSurfaceBrush(&pSurfaceBrush);
        if (FAILED(hr))
            return hr;

        ComPtr<wuc::ICompositionSurface> pSurface;
        hr = pDrawingSurface.As(pSurface);
        if (FAILED(hr))
            return hr;
        hr = pSurfaceBrush->put_Surface(pSurface.Get());
        if (FAILED(hr))
            return hr;
        hr = pSurfaceBrush->put_Stretch(wuc::CompositionStretch_None);
        if (FAILED(hr))
            return hr;

        hr = pDrawingSurface.As(pSurfaceInterop);
        if (FAILED(hr))
            return hr;
        hr = pSurfaceBrush.As(pBrush);
        if (FAILED(hr))
            return hr;
        return S_OK;
    }

    static HRESULT UcpInitializeVisual(
        UINT cx, UINT cy,
        const ComPtr<wuc::ISpriteVisual>& pSpriteVisual,
        const ComPtr<wuc::Desktop::IDesktopWindowTarget>& pDesktopTarget,
        const ComPtr<wuc::ICompositionBrush>& pBrush) noexcept
    {
        HRESULT hr;
        hr = pSpriteVisual->put_Brush(pBrush.Get());
        if (FAILED(hr))
            return hr;

        ComPtr<wuc::ICompositionTarget> pTarget;
        hr = pDesktopTarget.As(pTarget);
        if (FAILED(hr))
            return hr;
        ComPtr<wuc::IVisual> pVisual;
        hr = pSpriteVisual.As(pVisual);
        if (FAILED(hr))
            return hr;
        hr = pTarget->put_Root(pVisual.Get());
        if (FAILED(hr))
            return hr;
        hr = pVisual->put_Size({ (float)cx, (float)cy });
        if (FAILED(hr))
            return hr;
        return S_OK;
    }
#endif // ECK_OPT_DCOMP_WIN10
public:
    HRESULT Create(HWND hWnd, int cxClient, int cyClient, float fDpi) noexcept
    {
        HRESULT hr;
        const auto cx = (UINT)std::max(cxClient, 8);
        const auto cy = (UINT)std::max(cyClient, 8);
        CEasyD2D D2D{};

        switch (m_ePresentMode)
        {
        case PresentMode::BitBlitSwapChain:
        {
            auto Param = EZD2D_PARAM::MakeBitBlit(hWnd, cx, cy, fDpi);
            Param.eBitmapAlphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
            hr = D2D.Create(Param);
            if (FAILED(hr))
                return hr;
        }
        break;
        case PresentMode::FlipSwapChain:
        {
            auto Param = EZD2D_PARAM::MakeFlip(hWnd, cx, cy, fDpi);
            Param.eBitmapAlphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
            Param.uFlags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
            Param.cBuffer = m_cFlipBuffer;
            hr = D2D.Create(Param);
            if (FAILED(hr))
                return hr;
            ComPtr<IDXGISwapChain2> pSwapChain2;
            D2D.GetSwapChain().As(pSwapChain2);
            if (pSwapChain2)
            {
                pSwapChain2->SetMaximumFrameLatency(1);
                m_EventSwapChain.Attach(pSwapChain2->GetFrameLatencyWaitableObject());
            }
        }
        break;
        case PresentMode::WindowRenderTarget:
        {
            D2D1_RENDER_TARGET_PROPERTIES Prop;
            Prop.type = D2D1_RENDER_TARGET_TYPE_DEFAULT;
            Prop.pixelFormat = { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED };
            Prop.dpiX = Prop.dpiY = fDpi;
            Prop.usage = D2D1_RENDER_TARGET_USAGE_NONE;
            Prop.minLevel = D2D1_FEATURE_LEVEL_DEFAULT;

            D2D1_HWND_RENDER_TARGET_PROPERTIES PropWnd;
            PropWnd.hwnd = hWnd;
            PropWnd.pixelSize = { cx, cy };
            PropWnd.presentOptions = D2D1_PRESENT_OPTIONS_IMMEDIATELY;

            ComPtr<ID2D1HwndRenderTarget> pRenderTarget;
            hr = g_pD2DFactory->CreateHwndRenderTarget(Prop, PropWnd, &pRenderTarget);
            if (FAILED(hr))
                return hr;
            hr = pRenderTarget.As(D2D.GetDC());
            if (FAILED(hr))
                return hr;
            m_pWindowRenderTarget = std::move(pRenderTarget);
        }
        break;
        case PresentMode::UpdateLayeredWindow:
        {
            hr = D2D.CreateDeviceContext();
            if (FAILED(hr))
                return hr;
            hr = CreateGdiInteropBitmap(D2D, cx, cy, fDpi);
            if (FAILED(hr))
                return hr;
            hr = D2D.GetDC().As(m_pGdiInterop);
            if (FAILED(hr))
                return hr;
        }
        break;

#if ECK_OPT_DCOMP
        case PresentMode::DCompositionSurface:
        {
            const auto* const ptc = TcCurrent();
            ComPtr<IDCompositionTarget> pTarget;
            hr = ptc->pDCompositionDevice->CreateTargetForHwnd(hWnd, true, &pTarget);
            if (FAILED(hr))
                return hr;

            ComPtr<IDCompositionSurface> pSurface;
            hr = DcpCreateSurface(ptc, cx, cy, pSurface);
            if (FAILED(hr))
                return hr;

            ComPtr<IDCompositionVisual> pVisual;
            hr = ptc->pDCompositionDevice->CreateVisual(&pVisual);
            if (FAILED(hr))
                return hr;
            hr = DcpInitializeVisual(ptc, pVisual, pTarget, pSurface.Get());
            if (FAILED(hr))
                return hr;

            hr = D2D.CreateDeviceContext();
            if (FAILED(hr))
                return hr;
            m_pDcTarget = std::move(pTarget);
            m_pDcVisual = std::move(pVisual);
            m_pDcSurface = std::move(pSurface);
        }
        break;
        case PresentMode::DCompositionVisual:
        {
            const auto* const ptc = TcCurrent();

            ComPtr<IDCompositionSurface> pSurface;
            hr = DcpCreateSurface(ptc, cx, cy, pSurface);
            if (FAILED(hr))
                return hr;

            hr = m_pDcVisual->SetContent(pSurface.Get());
            if (FAILED(hr))
                return hr;

            hr = D2D.CreateDeviceContext();
            if (FAILED(hr))
                return hr;
            m_pDcSurface = std::move(pSurface);
        }
        break;
        case PresentMode::DCompositionSwapChain:
        {
            auto Param = EZD2D_PARAM::MakeFlip(hWnd, cx, cy, fDpi);
            Param.eBitmapAlphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
            Param.cBuffer = m_cFlipBuffer;
            Param.uAlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
            Param.uScaling = DXGI_SCALING_STRETCH;
            Param.uFlags = 0u;
            hr = D2D.CreateComposition(Param);
            if (FAILED(hr))
                return hr;

            const auto* const ptc = TcCurrent();

            ComPtr<IDCompositionTarget> pTarget;
            hr = ptc->pDCompositionDevice->CreateTargetForHwnd(hWnd, true, &pTarget);
            if (FAILED(hr))
                return hr;
            ComPtr<IDCompositionVisual> pVisual;
            hr = ptc->pDCompositionDevice->CreateVisual(&pVisual);
            if (FAILED(hr))
                return hr;
            hr = DcpInitializeVisual(ptc, pVisual, pTarget, D2D.GetSwapChain().Get());
            if (FAILED(hr))
                return hr;

            m_pDcTarget = std::move(pTarget);
            m_pDcVisual = std::move(pVisual);
        }
        break;
#else
        case PresentMode::DCompositionSurface:
        case PresentMode::DCompositionVisual:
        case PresentMode::DCompositionSwapChain:
            return E_NOTIMPL;
#endif // ECK_OPT_DCOMP

#if ECK_OPT_DCOMP_WIN10
        case PresentMode::UiCompositionSurface:
        {
            const auto* const ptc = TcCurrent();

            ComPtr<wuc::Desktop::IDesktopWindowTarget> pDesktopTarget;
            hr = ptc->pCompositorDesktopInterop->CreateDesktopWindowTarget(
                hWnd, true, &pDesktopTarget);
            if (FAILED(hr))
                return hr;

            ComPtr<wuc::ICompositionDrawingSurfaceInterop> pSurfaceInterop;
            ComPtr<wuc::ICompositionBrush> pBrush;
            hr = UcpCreateSurface(ptc, cx, cy, pSurfaceInterop, pBrush);
            if (FAILED(hr))
                return hr;

            ComPtr<wuc::ISpriteVisual> pSpriteVisual;
            hr = ptc->pCompositor->CreateSpriteVisual(&pSpriteVisual);
            if (FAILED(hr))
                return hr;
            hr = UcpInitializeVisual(
                cx, cy, pSpriteVisual, pDesktopTarget, pBrush);
            if (FAILED(hr))
                return hr;

            hr = D2D.CreateDeviceContext();
            if (FAILED(hr))
                return hr;
            m_pUcDesktopTarget = std::move(pDesktopTarget);
            m_pUcVisual = std::move(pSpriteVisual);
            m_pUcDrawingSurface = std::move(pSurfaceInterop);
        }
        break;
        case PresentMode::UiCompositionVisual:
        {
            const auto* const ptc = TcCurrent();
            ComPtr<wuc::ICompositionDrawingSurfaceInterop> pSurfaceInterop;
            ComPtr<wuc::ICompositionBrush> pBrush;
            hr = UcpCreateSurface(ptc, cx, cy, pSurfaceInterop, pBrush);
            if (FAILED(hr))
                return hr;
            hr = m_pUcVisual->put_Brush(pBrush.Get());
            if (FAILED(hr))
                return hr;

            hr = D2D.CreateDeviceContext();
            if (FAILED(hr))
                return hr;
            m_pUcDrawingSurface = std::move(pSurfaceInterop);
        }
        break;
        case PresentMode::UiCompositionSwapChain:
        {
            auto Param = EZD2D_PARAM::MakeFlip(hWnd, cx, cy, fDpi);
            Param.eBitmapAlphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
            Param.cBuffer = m_cFlipBuffer;
            Param.uAlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
            Param.uScaling = DXGI_SCALING_STRETCH;
            hr = D2D.CreateComposition(Param);
            if (FAILED(hr))
                return hr;

            const auto* const ptc = TcCurrent();
            ComPtr<wuc::Desktop::IDesktopWindowTarget> pDesktopTarget;
            hr = ptc->pCompositorDesktopInterop->CreateDesktopWindowTarget(
                hWnd, true, &pDesktopTarget);
            if (FAILED(hr))
                return hr;

            ComPtr<wuc::ICompositionSurface> pSurface;
            hr = ptc->pCompositorInterop->CreateCompositionSurfaceForSwapChain(
                D2D.GetSwapChain().Get(), &pSurface);
            if (FAILED(hr))
                return hr;
            ComPtr<wuc::ICompositionSurfaceBrush> pSurfaceBrush;
            hr = ptc->pCompositor->CreateSurfaceBrush(&pSurfaceBrush);
            if (FAILED(hr))
                return hr;
            hr = pSurfaceBrush->put_Surface(pSurface.Get());
            if (FAILED(hr))
                return hr;
            hr = pSurfaceBrush->put_Stretch(wuc::CompositionStretch_None);
            if (FAILED(hr))
                return hr;
            ComPtr<wuc::ICompositionBrush> pBrush;
            hr = pSurfaceBrush.As(pBrush);
            if (FAILED(hr))
                return hr;

            ComPtr<wuc::ISpriteVisual> pSpriteVisual;
            hr = ptc->pCompositor->CreateSpriteVisual(&pSpriteVisual);
            if (FAILED(hr))
                return hr;
            hr = UcpInitializeVisual(
                cx, cy, pSpriteVisual, pDesktopTarget, pBrush);
            if (FAILED(hr))
                return hr;

            m_pUcDesktopTarget = std::move(pDesktopTarget);
            m_pUcVisual = std::move(pSpriteVisual);
        }
        break;
#else
        case PresentMode::UiCompositionSurface:
        case PresentMode::UiCompositionVisual:
        case PresentMode::UiCompositionSwapChain:
            return E_NOTIMPL;
#endif // ECK_OPT_DCOMP_WIN10
        default:
            return E_INVALIDARG;
        }

        m_D2D = std::move(D2D);
        m_D2D.GetDC()->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        if (m_ePresentMode != PresentMode::WindowRenderTarget)
            m_D2D.GetDC()->SetDpi(fDpi, fDpi);
        return S_OK;
    }

    void Destroy() noexcept
    {
        m_D2D.Clear();
        m_pWindowRenderTarget.Clear();
        m_pGdiInterop.Clear();

        m_EventSwapChain.Clear();

#if ECK_OPT_DCOMP_WIN10
        m_pUcDesktopTarget.Clear();
        m_pUcVisual.Clear();
        m_pUcDrawingSurface.Clear();
#endif // ECK_OPT_DCOMP_WIN10

#if ECK_OPT_DCOMP
        m_pDcTarget.Clear();
        m_pDcVisual.Clear();
        m_pDcSurface.Clear();

        if (m_ePresentMode == PresentMode::DCompositionSurface ||
            m_ePresentMode == PresentMode::DCompositionVisual ||
            m_ePresentMode == PresentMode::DCompositionSwapChain)
        {
            const auto* const ptc = TcCurrent();
            if (ptc->pDCompositionDevice)
            {
                ptc->pDCompositionDevice->Commit();
                ptc->pDCompositionDevice->WaitForCommitCompletion();
            }
        }
#endif // ECK_OPT_DCOMP
    }

    HRESULT ReSize(int cxClient, int cyClient, float fDpi) noexcept
    {
        HRESULT hr;
        const auto cx = (UINT)std::max(cxClient, 8);
        const auto cy = (UINT)std::max(cyClient, 8);

        switch (m_ePresentMode)
        {
        case PresentMode::BitBlitSwapChain:
            return m_D2D.ReSizeSwapChain(
                1,
                cx, cy,
                fDpi,
                0,
                D2D1_ALPHA_MODE_PREMULTIPLIED);
        case PresentMode::FlipSwapChain:
            return m_D2D.ReSizeSwapChain(
                m_cFlipBuffer,
                cx, cy,
                fDpi,
                DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT,
                D2D1_ALPHA_MODE_PREMULTIPLIED);

#if ECK_OPT_DCOMP
        case PresentMode::DCompositionSwapChain:
            return m_D2D.ReSizeSwapChain(
                m_cFlipBuffer,
                cx, cy,
                fDpi,
                0,
                D2D1_ALPHA_MODE_PREMULTIPLIED);
#else
        case PresentMode::DCompositionSwapChain:
            return E_NOTIMPL;
#endif // ECK_OPT_DCOMP

#if ECK_OPT_DCOMP_WIN10
        case PresentMode::UiCompositionSwapChain:
        {
            hr = m_D2D.ReSizeSwapChain(
                m_cFlipBuffer,
                cx, cy,
                fDpi,
                0,
                D2D1_ALPHA_MODE_PREMULTIPLIED);
            if (FAILED(hr))
                return hr;
            if (!m_pUcVisual)
                return E_UNEXPECTED;
            ComPtr<wuc::IVisual> pVisual;
            hr = m_pUcVisual.As(pVisual);
            if (FAILED(hr))
                return hr;
            return pVisual->put_Size({ (float)cx, (float)cy });
        }
#else
        case PresentMode::UiCompositionSwapChain:
            return E_NOTIMPL;
#endif // ECK_OPT_DCOMP_WIN10

        case PresentMode::WindowRenderTarget:
            return m_pWindowRenderTarget->Resize({ cx, cy });
        case PresentMode::UpdateLayeredWindow:
            return CreateGdiInteropBitmap(m_D2D, cx, cy, fDpi);

#if ECK_OPT_DCOMP
        case PresentMode::DCompositionSurface:
        case PresentMode::DCompositionVisual:
        {
            ComPtr<IDCompositionSurface> pSurface;
            hr = DcpCreateSurface(TcCurrent(), cx, cy, pSurface);
            if (FAILED(hr))
                return hr;
            hr = m_pDcVisual->SetContent(pSurface.Get());
            if (FAILED(hr))
                return hr;
            m_pDcSurface = std::move(pSurface);
        }
        return S_OK;
#else
        case PresentMode::DCompositionSurface:
        case PresentMode::DCompositionVisual:
            return E_NOTIMPL;
#endif // ECK_OPT_DCOMP

#if ECK_OPT_DCOMP_WIN10
        case PresentMode::UiCompositionSurface:
        case PresentMode::UiCompositionVisual:
        {
            ComPtr<wuc::ICompositionDrawingSurfaceInterop> pSurfaceInterop;
            ComPtr<wuc::ICompositionBrush> pBrush;
            hr = UcpCreateSurface(TcCurrent(), cx, cy, pSurfaceInterop, pBrush);
            if (FAILED(hr))
                return hr;
            hr = m_pUcVisual->put_Brush(pBrush.Get());
            if (FAILED(hr))
                return hr;
            ComPtr<wuc::IVisual> pVisual;
            hr = m_pUcVisual.As(pVisual);
            if (FAILED(hr))
                return hr;
            hr = pVisual->put_Size({ (float)cx, (float)cy });
            if (FAILED(hr))
                return hr;
            m_pUcDrawingSurface = std::move(pSurfaceInterop);
        }
        return S_OK;
#else
        case PresentMode::UiCompositionSurface:
        case PresentMode::UiCompositionVisual:
            return E_NOTIMPL;
#endif // ECK_OPT_DCOMP_WIN10
        }
        return E_UNEXPECTED;
    }

    bool CheckThreadContext() const noexcept
    {
        const auto* const ptc = TcCurrent();
        if (!ptc)
            return false;
        switch (m_ePresentMode)
        {
        case PresentMode::DCompositionSurface:
        case PresentMode::DCompositionVisual:
        case PresentMode::DCompositionSwapChain:
#if ECK_OPT_DCOMP
            return !!ptc->pDCompositionDevice;
#else
            return false;
#endif // ECK_OPT_DCOMP

        case PresentMode::UiCompositionSurface:
        case PresentMode::UiCompositionVisual:
        case PresentMode::UiCompositionSwapChain:
#if ECK_OPT_DCOMP_WIN10
            return !!ptc->pCompositor;
#else
            return false;
#endif // ECK_OPT_DCOMP_WIN10
        }
        return true;
    }

    EckInlineNdCe auto& GetDC() const noexcept { return m_D2D.GetDC(); }
    EckInlineNdCe auto& GetGdiInterop() const noexcept { return m_pGdiInterop; }

    EckInlineNdCe auto GetPresentMode() const noexcept { return m_ePresentMode; }
    EckInlineCe void SetPresentMode(PresentMode e) noexcept { m_ePresentMode = e; }

    EckInline void ScSetFlipBufferCount(UINT c) noexcept
    {
        if (c < 2 || c > 16)
            return;
        m_cFlipBuffer = (BYTE)c;
    }
    EckInlineNdCe UINT ScGetFlipBufferCount() const noexcept
    {
        return m_cFlipBuffer;
    }

    void ScPresent(_In_opt_ const DXGI_PRESENT_PARAMETERS* pParams) noexcept
    {
        if (pParams)
            m_D2D.GetSwapChain()->Present1(0, 0, pParams);
        else
            m_D2D.GetSwapChain()->Present(0, 0);
    }

    void ScWaitForPresentable() const noexcept
    {
        WaitObject(m_EventSwapChain);
    }

#if ECK_OPT_DCOMP
    void DcSetVisual(_In_ IDCompositionVisual* pVisual) noexcept
    {
        if (m_ePresentMode != PresentMode::DCompositionVisual ||
            !pVisual || m_pDcVisual || m_pDcSurface)
            return;
        m_pDcVisual = pVisual;
    }
#endif // ECK_OPT_DCOMP

#if ECK_OPT_DCOMP_WIN10
    void DcSetVisual(_In_ wuc::ISpriteVisual* pVisual) noexcept
    {
        if (m_ePresentMode != PresentMode::UiCompositionVisual ||
            !pVisual || m_pUcVisual || m_pUcDrawingSurface)
            return;
        m_pUcVisual = pVisual;
    }
#endif // ECK_OPT_DCOMP_WIN10

    HRESULT DcCommit() noexcept
    {
#if ECK_OPT_DCOMP
        return TcCurrent()->pDCompositionDevice->Commit();
#else
        return E_NOTIMPL;
#endif // ECK_OPT_DCOMP
    }

    HRESULT DcBeginDrawSurface(
        const RECT* prc,
        _Out_ IDXGISurface1*& pDxgiSurface,
        _Out_ POINT* ppt) noexcept
    {
#if ECK_OPT_DCOMP_WIN10
        if (m_pUcDrawingSurface)
            return m_pUcDrawingSurface->BeginDraw(prc, IID_PPV_ARGS(&pDxgiSurface), ppt);
#endif // ECK_OPT_DCOMP_WIN10

#if ECK_OPT_DCOMP
        if (m_pDcSurface)
            return m_pDcSurface->BeginDraw(prc, IID_PPV_ARGS(&pDxgiSurface), ppt);
#endif // ECK_OPT_DCOMP

        return E_NOTIMPL;
    }
    HRESULT DcEndDrawSurface() noexcept
    {
#if ECK_OPT_DCOMP_WIN10
        if (m_pUcDrawingSurface)
            return m_pUcDrawingSurface->EndDraw();
#endif // ECK_OPT_DCOMP_WIN10

#if ECK_OPT_DCOMP
        if (m_pDcSurface)
            return m_pDcSurface->EndDraw();
#endif // ECK_OPT_DCOMP

        return E_NOTIMPL;
    }
};
ECK_DUI_NAMESPACE_END
ECK_NAMESPACE_END