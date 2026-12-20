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

    ComPtr<IDCompositionTarget> m_pDcTarget{};
    ComPtr<IDCompositionVisual> m_pDcVisual{};
    ComPtr<IDCompositionSurface> m_pDcSurface{};

    ComPtr<wuc::Desktop::IDesktopWindowTarget> m_pUcDesktopTarget{};
    ComPtr<wuc::ISpriteVisual> m_pUcVisual{};
    ComPtr<wuc::ICompositionDrawingSurfaceInterop> m_pUcDrawingSurface{};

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
        pDrawingSurface.As(pSurface);
        hr = pSurfaceBrush->put_Surface(pSurface.Get());
        if (FAILED(hr))
            return hr;

        pDrawingSurface.As(pSurfaceInterop);
        pSurfaceBrush.As(pBrush);
        return S_OK;
    }

    static HRESULT UcpInitializeVisual(
        const ThreadContext* ptc,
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
        pDesktopTarget.As(pTarget);
        ComPtr<wuc::IVisual> pVisual;
        pSpriteVisual.As(pVisual);
        hr = pTarget->put_Root(pVisual.Get());
        if (FAILED(hr))
            return hr;
        hr = pVisual->put_Size({ (float)cx, (float)cy });
        if (FAILED(hr))
            return hr;
        return S_OK;
    }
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
            hr = m_D2D.Create(Param);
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
            hr = m_D2D.Create(Param);
            if (FAILED(hr))
                return hr;
            ComPtr<IDXGISwapChain2> pSwapChain2;
            m_D2D.GetSwapChain().As(pSwapChain2);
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
            hr = pRenderTarget.As(m_D2D.GetDC());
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
            m_D2D = std::move(D2D);
        }
        break;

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

            hr = m_D2D.CreateDeviceContext();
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
            hr = ptc->pDCompositionDevice->Commit();
            if (FAILED(hr))
                return hr;

            hr = m_D2D.CreateDeviceContext();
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
            hr = DcpInitializeVisual(ptc, pVisual, pTarget, m_D2D.GetSwapChain().Get());
            if (FAILED(hr))
                return hr;

            m_D2D = std::move(D2D);
            m_pDcTarget = std::move(pTarget);
            m_pDcVisual = std::move(pVisual);
        }
        break;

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
                ptc, cx, cy, pSpriteVisual, pDesktopTarget, pBrush);
            if (FAILED(hr))
                return hr;

            hr = m_D2D.CreateDeviceContext();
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

            hr = m_D2D.CreateDeviceContext();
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
            ComPtr<wuc::ICompositionBrush> pBrush;
            pSurfaceBrush.As(pBrush);

            ComPtr<wuc::ISpriteVisual> pSpriteVisual;
            hr = ptc->pCompositor->CreateSpriteVisual(&pSpriteVisual);
            if (FAILED(hr))
                return hr;
            hr = UcpInitializeVisual(
                ptc, cx, cy, pSpriteVisual, pDesktopTarget, pBrush);
            if (FAILED(hr))
                return hr;

            m_D2D = std::move(D2D);
            m_pUcDesktopTarget = std::move(pDesktopTarget);
            m_pUcVisual = std::move(pSpriteVisual);
        }
        break;
        }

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

        m_pDcTarget.Clear();
        m_pDcVisual.Clear();
        m_pDcSurface.Clear();

        m_pUcDesktopTarget.Clear();
        m_pUcVisual.Clear();
        m_pUcDrawingSurface.Clear();

        if (m_ePresentMode == PresentMode::DCompositionSurface ||
            m_ePresentMode == PresentMode::DCompositionVisual ||
            m_ePresentMode == PresentMode::DCompositionSwapChain)
        {
            const auto& pDevice = TcCurrent()->pDCompositionDevice;
            pDevice->Commit();
            pDevice->WaitForCommitCompletion();
        }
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
        case PresentMode::DCompositionSwapChain:
        case PresentMode::UiCompositionSwapChain:
            return m_D2D.ReSizeSwapChain(
                m_cFlipBuffer,
                cx, cy,
                fDpi,
                0,
                D2D1_ALPHA_MODE_PREMULTIPLIED);
        case PresentMode::WindowRenderTarget:
            return m_pWindowRenderTarget->Resize({ cx, cy });
        case PresentMode::UpdateLayeredWindow:
            return CreateGdiInteropBitmap(m_D2D, cx, cy, fDpi);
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
            m_pUcDrawingSurface = std::move(pSurfaceInterop);
        }
        return S_OK;
        }
        return E_UNEXPECTED;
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

    void DcSetVisual(_In_ IDCompositionVisual* pVisual) noexcept
    {
        if (m_ePresentMode != PresentMode::DCompositionVisual ||
            m_pDcVisual || m_pDcSurface)
            return;
        m_pDcVisual = pVisual;
    }
    void DcSetVisual(_In_ wuc::ISpriteVisual* pVisual) noexcept
    {
        if (m_ePresentMode != PresentMode::UiCompositionVisual ||
            m_pUcVisual || m_pUcDrawingSurface)
            return;
        m_pUcVisual = pVisual;
    }

    HRESULT DcBeginDrawSurface(
        const RECT* prc,
        _Out_ IDXGISurface1*& pDxgiSurface,
        _Out_ POINT* ppt) noexcept
    {
        if (m_pUcDrawingSurface)
            return m_pUcDrawingSurface->BeginDraw(prc, IID_PPV_ARGS(&pDxgiSurface), ppt);
        return m_pDcSurface->BeginDraw(prc, IID_PPV_ARGS(&pDxgiSurface), ppt);
    }
    HRESULT DcEndDrawSurface() noexcept
    {
        if (m_pUcDrawingSurface)
            return m_pUcDrawingSurface->EndDraw();
        return m_pDcSurface->EndDraw();
    }
};
ECK_DUI_NAMESPACE_END
ECK_NAMESPACE_END