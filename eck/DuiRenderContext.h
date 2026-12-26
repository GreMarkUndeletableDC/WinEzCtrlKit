#pragma once
#include "ThreadContext.h"
#include "CEasyD2D.h"
#include "CWaitableObject.h"
#include "CMemoryDC.h"
#include "MemoryUtility.h"

ECK_NAMESPACE_BEGIN
ECK_DUI_NAMESPACE_BEGIN
enum class PresentMode : BYTE
{
    BitBlitSwapChain,
    FlipSwapChain,
    WindowRenderTarget,
    UpdateLayeredWindow,
    DCompositionSurface,
    DCompositionSwapChain,
    UiCompositionSurface,
    UiCompositionSwapChain,
};

// 提供图形堆栈的生命周期管理
class CRenderContext
{
private:
    ComPtr<ID3D11DeviceContext> m_pD3DContext{};
    CEasyD2D m_D2D{};
    CWaitableObject m_EventSwapChain{};
    ComPtr<ID2D1HwndRenderTarget> m_pWindowRenderTarget{};

    ComPtr<ID3D11Texture2D> m_pTextureTarget{};
    ComPtr<ID3D11Texture2D> m_pTextureStage{};
    void* m_pGdiBufferPixel{};
    CMemoryDC m_Gdi{};
    int m_cxGdiBuffer{}, m_cyGdiBuffer{};

#if ECK_OPT_DCOMP
    ComPtr<IDCompositionTarget> m_pDcTarget{};
    ComPtr<IDCompositionVisual> m_pDcVisual{};
    ComPtr<IDCompositionSurface> m_pDcSurface{};
#endif // ECK_OPT_DCOMP

#if ECK_OPT_DCOMP_WIN10
    ComPtr<wuc::Desktop::IDesktopWindowTarget> m_pUcTarget{};
    ComPtr<wuc::ISpriteVisual> m_pUcVisual{};
    ComPtr<wuc::ICompositionDrawingSurfaceInterop> m_pUcSurface{};
#endif // ECK_OPT_DCOMP_WIN10

    PresentMode m_ePresentMode{ PresentMode::FlipSwapChain };
    BYTE m_cFlipBuffer{ 2 };

    HRESULT InitializeGdiInterop(const ComPtr<ID2D1Bitmap1>& pBitmap) noexcept
    {
        HRESULT hr;
        ComPtr<IDXGISurface> pDxgiSurface;
        hr = pBitmap->GetSurface(&pDxgiSurface);
        if (FAILED(hr))
            return hr;
        ComPtr<ID3D11Texture2D> pTexture;
        hr = pDxgiSurface.As(pTexture);
        if (FAILED(hr))
            return hr;

        D3D11_TEXTURE2D_DESC Desc{};
        pTexture->GetDesc(&Desc);
        Desc.Usage = D3D11_USAGE_STAGING;
        Desc.BindFlags = 0;
        Desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> pBuffer;
        hr = g_pD3D11Device->CreateTexture2D(&Desc, nullptr, &pBuffer);
        if (FAILED(hr))
            return hr;

        const auto hDC = ::GetDC(nullptr);
        m_Gdi.DibFromDC(hDC, Desc.Width, Desc.Height, &m_pGdiBufferPixel);
        ReleaseDC(nullptr, hDC);
        m_cxGdiBuffer = (int)Desc.Width;
        m_cyGdiBuffer = (int)Desc.Height;
        m_pTextureTarget = std::move(pTexture);
        m_pTextureStage = std::move(pBuffer);
        return S_OK;
    }

#if ECK_OPT_DCOMP
    static HRESULT DcpCreateSurface(
        const ThreadContext* ptc,
        Eck_Out_buffer_ ComPtr<IDCompositionSurface>& pSurface,
        UINT cx, UINT cy) noexcept
    {
        return ptc->pDCompositionDevice->CreateSurface(
            cx, cy,
            DXGI_FORMAT_B8G8R8A8_UNORM,
            DXGI_ALPHA_MODE_PREMULTIPLIED,
            &pSurface);
    }

    static HRESULT DcpCreateVisual(
        const ThreadContext* ptc,
        Eck_Out_buffer_ ComPtr<IDCompositionVisual>& pVisual,
        const ComPtr<IDCompositionTarget>& pTarget,
        IUnknown* pSurface) noexcept
    {
        HRESULT hr;
        hr = ptc->pDCompositionDevice->CreateVisual(&pVisual);
        if (FAILED(hr))
            return hr;
        hr = pVisual->SetContent(pSurface);
        if (FAILED(hr))
            return hr;
        hr = pTarget->SetRoot(pVisual.Get());
        if (FAILED(hr))
            return hr;
        return S_OK;
    }
#endif // ECK_OPT_DCOMP

#if ECK_OPT_DCOMP_WIN10
    static HRESULT UcpCreateBrush(
        const ThreadContext* ptc,
        Eck_Out_buffer_ ComPtr<wuc::ICompositionBrush>& pBrush,
        const ComPtr<wuc::ICompositionSurface>& pSurface) noexcept
    {
        HRESULT hr;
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
        hr = pSurfaceBrush.As(pBrush);
        if (FAILED(hr))
            return hr;
        return S_OK;
    }

    static HRESULT UcpCreateContent(
        const ThreadContext* ptc,
        Eck_Out_buffer_ ComPtr<wuc::ICompositionDrawingSurfaceInterop>& pSurfaceInterop,
        Eck_Out_buffer_ ComPtr<wuc::ICompositionBrush>& pBrush,
        UINT cx, UINT cy) noexcept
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
        ComPtr<wuc::ICompositionSurface> pSurface;
        hr = pDrawingSurface.As(pSurface);
        if (FAILED(hr))
            return hr;
        hr = UcpCreateBrush(ptc, pBrush, pSurface);
        if (FAILED(hr))
            return hr;
        hr = pDrawingSurface.As(pSurfaceInterop);
        if (FAILED(hr))
            return hr;
        return S_OK;
    }

    static HRESULT UcpCreateContentFromSwapChain(
        const ThreadContext* ptc,
        Eck_Out_buffer_ ComPtr<wuc::ICompositionBrush>& pBrush,
        const ComPtr<IDXGISwapChain1>& pSwapChain) noexcept
    {
        HRESULT hr;
        ComPtr<wuc::ICompositionSurface> pSurface;
        hr = ptc->pCompositorInterop->CreateCompositionSurfaceForSwapChain(
            pSwapChain.Get(), &pSurface);
        if (FAILED(hr))
            return hr;
        hr = UcpCreateBrush(ptc, pBrush, pSurface);
        if (FAILED(hr))
            return hr;
        return S_OK;
    }

    static HRESULT UcpCreateVisual(
        const ThreadContext* ptc,
        Eck_Out_buffer_ ComPtr<wuc::ISpriteVisual>& pSpriteVisual,
        UINT cx, UINT cy,
        const ComPtr<wuc::Desktop::IDesktopWindowTarget>& pDesktopTarget,
        const ComPtr<wuc::ICompositionBrush>& pBrush) noexcept
    {
        HRESULT hr;
        hr = ptc->pCompositor->CreateSpriteVisual(pSpriteVisual.AtClear());
        if (FAILED(hr))
            return hr;
        hr = pSpriteVisual->put_Brush(pBrush.Get());
        if (FAILED(hr))
            return hr;
        ComPtr<wuc::IVisual> pVisual;
        hr = pSpriteVisual.As(pVisual);
        if (FAILED(hr))
            return hr;
        hr = pVisual->put_Size({ (float)cx, (float)cy });
        if (FAILED(hr))
            return hr;

        ComPtr<wuc::ICompositionTarget> pTarget;
        hr = pDesktopTarget.As(pTarget);
        if (FAILED(hr))
            return hr;
        hr = pTarget->put_Root(pVisual.Get());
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
            hr = D2D.CreateBitmapTarget(cx, cy, fDpi, D2D1_ALPHA_MODE_PREMULTIPLIED);
            if (FAILED(hr))
                return hr;
            hr = InitializeGdiInterop(D2D.GetBitmap());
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
            hr = DcpCreateSurface(ptc, pSurface, cx, cy);
            if (FAILED(hr))
                return hr;
            ComPtr<IDCompositionVisual> pVisual;
            hr = DcpCreateVisual(ptc, pVisual, pTarget, pSurface.Get());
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
            hr = DcpCreateVisual(ptc, pVisual, pTarget, D2D.GetSwapChain().Get());
            if (FAILED(hr))
                return hr;

            m_pDcTarget = std::move(pTarget);
            m_pDcVisual = std::move(pVisual);
        }
        break;
#else
        case PresentMode::DCompositionSurface:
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
            hr = UcpCreateContent(ptc, pSurfaceInterop, pBrush, cx, cy);
            if (FAILED(hr))
                return hr;
            ComPtr<wuc::ISpriteVisual> pSpriteVisual;
            hr = UcpCreateVisual(
                ptc, pSpriteVisual, cx, cy, pDesktopTarget, pBrush);
            if (FAILED(hr))
                return hr;

            hr = D2D.CreateDeviceContext();
            if (FAILED(hr))
                return hr;
            m_pUcTarget = std::move(pDesktopTarget);
            m_pUcVisual = std::move(pSpriteVisual);
            m_pUcSurface = std::move(pSurfaceInterop);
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
            ComPtr<wuc::ICompositionBrush> pBrush;
            hr = UcpCreateContentFromSwapChain(ptc, pBrush, D2D.GetSwapChain());
            if (FAILED(hr))
                return hr;
            ComPtr<wuc::ISpriteVisual> pSpriteVisual;
            hr = UcpCreateVisual(
                ptc, pSpriteVisual, cx, cy, pDesktopTarget, pBrush);
            if (FAILED(hr))
                return hr;

            m_pUcTarget = std::move(pDesktopTarget);
            m_pUcVisual = std::move(pSpriteVisual);
        }
        break;
#else
        case PresentMode::UiCompositionSurface:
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
        g_pD3D11Device->GetImmediateContext(&m_pD3DContext);
        return S_OK;
    }

    void Destroy() noexcept
    {
        m_pD3DContext.Clear();
        m_D2D.Clear();
        m_EventSwapChain.Clear();
        m_pWindowRenderTarget.Clear();

        m_pTextureTarget.Clear();
        m_pTextureStage.Clear();
        m_pGdiBufferPixel = nullptr;
        m_Gdi.Destroy();

#if ECK_OPT_DCOMP_WIN10
        m_pUcTarget.Clear();
        m_pUcVisual.Clear();
        m_pUcSurface.Clear();
#endif // ECK_OPT_DCOMP_WIN10

#if ECK_OPT_DCOMP
        m_pDcTarget.Clear();
        m_pDcVisual.Clear();
        m_pDcSurface.Clear();

        if (m_ePresentMode == PresentMode::DCompositionSurface ||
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

        case PresentMode::DCompositionSwapChain:
#if ECK_OPT_DCOMP
            return m_D2D.ReSizeSwapChain(
                m_cFlipBuffer,
                cx, cy,
                fDpi,
                0,
                D2D1_ALPHA_MODE_PREMULTIPLIED);
#else
            return E_NOTIMPL;
#endif // ECK_OPT_DCOMP

        case PresentMode::UiCompositionSwapChain:
#if ECK_OPT_DCOMP_WIN10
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
            return E_NOTIMPL;
#endif // ECK_OPT_DCOMP_WIN10

        case PresentMode::WindowRenderTarget:
            return m_pWindowRenderTarget->Resize({ cx, cy });
        case PresentMode::UpdateLayeredWindow:
            hr = m_D2D.ReSizeBitmapTarget(cx, cy, fDpi, D2D1_ALPHA_MODE_PREMULTIPLIED);
            if (FAILED(hr))
                return hr;
            return InitializeGdiInterop(m_D2D.GetBitmap());

        case PresentMode::DCompositionSurface:
#if ECK_OPT_DCOMP
        {
            ComPtr<IDCompositionSurface> pSurface;
            hr = DcpCreateSurface(TcCurrent(), pSurface, cx, cy);
            if (FAILED(hr))
                return hr;
            hr = m_pDcVisual->SetContent(pSurface.Get());
            if (FAILED(hr))
                return hr;
            m_pDcSurface = std::move(pSurface);
        }
        return S_OK;
#else
            return E_NOTIMPL;
#endif // ECK_OPT_DCOMP

        case PresentMode::UiCompositionSurface:
#if ECK_OPT_DCOMP_WIN10
        {
            ComPtr<wuc::ICompositionDrawingSurfaceInterop> pSurfaceInterop;
            ComPtr<wuc::ICompositionBrush> pBrush;
            hr = UcpCreateContent(TcCurrent(), pSurfaceInterop, pBrush, cx, cy);
            if (FAILED(hr))
                return hr;

            ComPtr<wuc::IVisual> pVisual;
            hr = m_pUcVisual.As(pVisual);
            if (FAILED(hr))
                return hr;
            hr = pVisual->put_Size({ (float)cx, (float)cy });
            if (FAILED(hr))
                return hr;
            hr = m_pUcVisual->put_Brush(pBrush.Get());
            if (FAILED(hr))
                return hr;
            m_pUcSurface = std::move(pSurfaceInterop);
        }
        return S_OK;
#else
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
        case PresentMode::DCompositionSwapChain:
#if ECK_OPT_DCOMP
            return !!ptc->pDCompositionDevice;
#else
            return false;
#endif // ECK_OPT_DCOMP

        case PresentMode::UiCompositionSurface:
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

    EckInlineNdCe auto GetPresentMode() const noexcept { return m_ePresentMode; }
    EckInlineCe void SetPresentMode(PresentMode e) noexcept { m_ePresentMode = e; }

    HRESULT GdiPresentLayeredWindow(HWND hWnd, int cx, int cy, const RECT* prcDirty) noexcept
    {
        HRESULT hr;
        if (prcDirty)
        {
            const D3D11_BOX Box
            {
                (UINT)prcDirty->left, (UINT)prcDirty->top, 0,
                (UINT)prcDirty->right, (UINT)prcDirty->bottom, 1
            };
            m_pD3DContext->CopySubresourceRegion(
                m_pTextureStage.Get(),
                0,
                (UINT)prcDirty->left, (UINT)prcDirty->top, 0,
                m_pTextureTarget.Get(),
                0,
                &Box);
        }
        else
            m_pD3DContext->CopyResource(
                m_pTextureStage.Get(), m_pTextureTarget.Get());


        D3D11_MAPPED_SUBRESOURCE Mapped{};
        hr = m_pD3DContext->Map(m_pTextureStage.Get(), 0, D3D11_MAP_READ, 0, &Mapped);
        if (FAILED(hr))
            return hr;
        if (prcDirty)
        {
            const auto cxDirty = prcDirty->right - prcDirty->left;
            const auto ocbLeft = prcDirty->left * 4;
            for (int y = prcDirty->top; y < prcDirty->bottom; ++y)
                MemCopy(
                    (BYTE*)m_pGdiBufferPixel + y * cx * 4 + ocbLeft,
                    (BYTE*)Mapped.pData + Mapped.RowPitch * y + ocbLeft,
                    cxDirty * 4);
        }
        else
        {
            for (int y = 0; y < m_cyGdiBuffer; ++y)
                MemCopy(
                    (BYTE*)m_pGdiBufferPixel + y * m_cxGdiBuffer * 4,
                    (BYTE*)Mapped.pData + Mapped.RowPitch * y,
                    m_cxGdiBuffer * 4);
        }
        m_pD3DContext->Unmap(m_pTextureStage.Get(), 0);

        const SIZE Size{ cx, cy };
        constexpr POINT ptSrc{};
        const UPDATELAYEREDWINDOWINFO ulwi
        {
            .cbSize = sizeof(ulwi),
            .psize = &Size,
            .hdcSrc = m_Gdi.GetDC(),
            .pptSrc = &ptSrc,
            .pblend = &BlendFunctionAlpha,
            .dwFlags = ULW_ALPHA,
            .prcDirty = prcDirty,
        };
        if (!UpdateLayeredWindowIndirect(hWnd, &ulwi))
            return HRESULT_FROM_WIN32(NaGetLastError());
        return S_OK;
    }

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
        if (m_pUcSurface)
            return m_pUcSurface->BeginDraw(prc, IID_PPV_ARGS(&pDxgiSurface), ppt);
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
        if (m_pUcSurface)
            return m_pUcSurface->EndDraw();
#endif // ECK_OPT_DCOMP_WIN10

#if ECK_OPT_DCOMP
        if (m_pDcSurface)
            return m_pDcSurface->EndDraw();
#endif // ECK_OPT_DCOMP

        return E_NOTIMPL;
    }

#if ECK_OPT_DCOMP_WIN10
    EckInlineNdCe auto& DcCompositorGetTarget() const noexcept { return m_pUcTarget; }
    EckInlineNdCe auto& DcCompositorGetVisual() const noexcept { return m_pUcVisual; }
#endif // ECK_OPT_DCOMP_WIN10
#if ECK_OPT_DCOMP
    EckInlineNdCe auto& DcGetTarget() const noexcept { return m_pDcTarget; }
    EckInlineNdCe auto& DcGetVisual() const noexcept { return m_pDcVisual; }
#endif // ECK_OPT_DCOMP
};
ECK_DUI_NAMESPACE_END
ECK_NAMESPACE_END