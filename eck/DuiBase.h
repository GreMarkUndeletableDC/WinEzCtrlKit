#pragma once
#include "DuiCompositor.h"
#include "DuiTheme.h"
#include "CEasyD2D.h"
#include "EasingCurve.h"
#include "CMessageTimer.h"
#ifdef _DEBUG
#include "Random.h"
#endif
#include "SystemHelper.h"

#include <dcomp.h>

ECK_NAMESPACE_BEGIN
ECK_DUI_NAMESPACE_BEGIN
/*
* 实现了以下事件
*
* WM_STYLECHANGED   (DWORD 旧样式, 0)
* WM_THEMECHANGED   (0          , 0)
* WM_DWMCOLORIZATIONCOLORCHANGED (0, 0)
*/
class CElement : public UiBasic::CElement<CElement, true>
{
    friend class CDuiWindow;
    using TBase = UiBasic::CElement<CElement, true>;
private:
    CCompositor* m_pCompositor{};

    CStringW m_rsText{};
    RcPtr<CTheme> m_pTheme{};
    ComPtr<IDWriteTextFormat> m_pTextFormat{};

    void InvalidateInternal(
        _In_opt_ const Kw::Rect* prcInEle,
        bool bUpdateNow,
        bool bClipToEle = true) noexcept;

    void SetStyleWorker(DWORD uStyle) noexcept;

    void PostMoveSize(bool bSize, bool bMove, const Kw::Rect& rcOld) noexcept;
public:
    bool Create(std::wstring_view svText, DWORD uStyle, DWORD dwExStyle,
        float x, float y, float cx, float cy, CElement* pParent,
        CDuiWindow* pWnd = nullptr, int iId = 0, PCVOID pData = nullptr) noexcept;

    void Destroy() noexcept;

    HRESULT EhUiaMakeInterface() noexcept override;

    bool EhTransform(_Inout_ Kw::Vector2& pt, bool bInClient) noexcept override
    {
        if (CompIsNeedCoordinateTransform())
        {
            if (bInClient)
                ClientToElement(pt);
            CompTransformCoordinate(pt, true);
            if (bInClient)
                ElementToClient(pt);
            return true;
        }
        return false;
    }

    virtual LRESULT OnEvent(UINT uMsg, WPARAM wParam, LPARAM lParam) noexcept;

    EckInlineNdCe CDuiWindow& GetWindow() const noexcept { return *(CDuiWindow*)GetContainer(); }
    EckInlineNdCe ID2D1DeviceContext* GetDC() const noexcept;

    void SetRect(const Kw::Rect& rc) noexcept
    {
        const auto rcOld = GetWholeRectInClient();
        __super::SetRect(rc);
        PostMoveSize(true, true, rcOld);
    }

    void SetPosition(float x, float y) noexcept
    {
        const auto rcOld = GetWholeRectInClient();
        __super::SetPosition(x, y);
        PostMoveSize(false, true, rcOld);
    }

    void SetSize(float cx, float cy) noexcept
    {
        const auto rcOld = GetWholeRectInClient();
        __super::SetSize(cx, cy);
        PostMoveSize(true, false, rcOld);
    }

    void LoShow(bool bShow) noexcept override { SetVisible(bShow); }

    void LoSetPosition(LYTPOINT pt) noexcept override { SetPosition((float)pt.x, (float)pt.y); }
    void LoSetSize(LYTSIZE size) noexcept override { SetSize((float)size.cx, (float)size.cy); }
    void LoSetRect(const LYTRECT& rc) noexcept override
    {
        SetRect({ (float)rc.x, (float)rc.y, float(rc.x + rc.cx), float(rc.y + rc.cy) });
    }

    using TBase::PixelToLogical;
    using TBase::LogicalToPixel;
    EckInlineCe void PixelToLogical(_Inout_ D2D1_POINT_2F& pt) const noexcept { PixelToLogical((Kw::Vector2&)pt); }
    EckInlineCe void LogicalToPixel(_Inout_ D2D1_POINT_2F& pt) const noexcept { LogicalToPixel((Kw::Vector2&)pt); }

    EckInlineNdCe D2D1_RECT_F GetRectInClientD2D() const noexcept { return Kw::MakeD2DRectF(GetRectInClient()); }
    EckInlineNdCe D2D1_RECT_F GetViewRectD2D() const noexcept { return Kw::MakeD2DRectF(GetViewRect()); }

    void SetText(std::wstring_view sv) noexcept
    {
        m_rsText.Assign(sv.data(), (int)sv.size());
        CallEvent(WM_SETTEXT, sv.size(), (LPARAM)sv.data());
    }
    EckInlineNdCe auto& GetText() const noexcept { return m_rsText; }
protected:
    EckInlineNdCe auto& GetTextMutable() noexcept { return m_rsText; }
public:
    void SetStyle(UINT uStyle) noexcept
    {
        const auto dwOldStyle = GetStyle();
        SetStyleWorker(uStyle);
        CallEvent(WM_STYLECHANGED, dwOldStyle, GetStyle());
    }

    using TBase::GetStyle;
    using TBase::SetZOrder;

    void SetVisible(bool b) noexcept
    {
        auto u = GetStyle();
        if (b)
            if (u & DES_VISIBLE)
                return;
            else
                u |= DES_VISIBLE;
        else
            if (u & DES_VISIBLE)
                u &= ~DES_VISIBLE;
            else
                return;
        SetStyle(u);
    }

    EckInline void SetTheme(CTheme* p) noexcept
    {
        m_pTheme = p;
        CallEvent(WM_THEMECHANGED, 0, 0);
    }
    EckInlineNdCe auto& GetTheme() const noexcept { return m_pTheme; }

    void SetCompositor(CCompositor* pCompositor, bool bAutoMarkParentComp = true) noexcept
    {
        if (m_pCompositor == pCompositor)
            return;
        if (m_pCompositor)
            m_pCompositor->Attach(nullptr);
        m_pCompositor = pCompositor;
        if (bAutoMarkParentComp)
            CompMarkChildrenParentComposited(!!m_pCompositor);
        if (m_pCompositor)
        {
            m_pCompositor->Attach(this);
            CompUpdateCompositedRect();
            CompMarkDirty();
        }
    }
    EckInlineNdCe CCompositor* GetCompositor() const noexcept { return m_pCompositor; }

    void SetTextFormat(IDWriteTextFormat* pTf) noexcept
    {
        m_pTextFormat = pTf;
        CallEvent(WM_SETFONT, 0, 0);
    }
    EckInlineNdCe auto& GetTextFormat() const noexcept { return m_pTextFormat; }

    EckInline void Invalidate(
        const Kw::Rect& rcInEle,
        bool bUpdateNow = true,
        bool bClipToEle = true) noexcept
    {
        InvalidateInternal(&rcInEle, bUpdateNow, bClipToEle);
    }
    EckInline void Invalidate(bool bUpdateNow = true) noexcept
    {
        InvalidateInternal(nullptr, bUpdateNow);
    }
    EckInline void Invalidate(
        const D2D1_RECT_F& rcInEle,
        bool bUpdateNow = true,
        bool bClipToEle = true) noexcept
    {
        InvalidateInternal(&Kw::MakeRect(rcInEle), bUpdateNow, bClipToEle);
    }

    void BeginPaint(_Out_ PAINTINFO& ps, WPARAM wParam, LPARAM lParam) noexcept;

    EckInline void EndPaint(const PAINTINFO& ps) noexcept
    {
        if (ps.bClip)
            GetDC()->PopAxisAlignedClip();
    }

    EckInline CElement* SetCapture() noexcept;
    EckInlineNdCe CElement* GetCapture() noexcept;
    EckInline void ReleaseCapture() noexcept;
    EckInline void SetFocus() noexcept;
    EckInlineNdCe CElement* GetFocus() noexcept;
    EckInline bool SetTimer(UINT_PTR uId, UINT uElapse) noexcept;
    EckInline bool KillTimer(UINT_PTR uId) noexcept;

    EckInlineNdCe bool IsValid() const noexcept { return !!__super::GetContainer(); }

    // 取完全包围元素的矩形，相对客户区
    EckInlineNdCe Kw::Rect GetWholeRectInClient() const noexcept
    {
        return (m_pCompositor && !m_pCompositor->IsInPlace()) ?
            Kw::MakeRect(m_pCompositor->EleGetCompositedRect()) : GetRectInClient();
    }

    EckInlineNdCe CElement* CompGetFirstCompositedAncestor() const noexcept
    {
        if (GetStyle() & DES_PARENT_COMP)
        {
            auto pParent = EtParent();
            while (pParent && !pParent->m_pCompositor)
                pParent = pParent->EtParent();
            return pParent;
        }
        return nullptr;
    }

    EckInline void CompUpdateCompositedRect() noexcept
    {
        m_pCompositor->EleUpdateCompositedRect(GetRectInClientD2D());
    }

    EckInlineNdCe const D2D1_RECT_F& CompGetCompositedRect() const noexcept
    {
        return m_pCompositor->EleGetCompositedRect();
    }
    EckInlineNdCe const D2D1_RECT_F& CompGetRealCompositedRect() const noexcept
    {
        return m_pCompositor->EleGetRealCompositedRect();
    }

    EckInlineNdCe bool CompIsNeedCoordinateTransform() const noexcept
    {
        return m_pCompositor || (GetStyle() & DES_PARENT_COMP);
    }

    // 坐标相对元素
    void CompTransformCoordinate(_Inout_ Kw::Vector2& pt, bool bNormalToComposited) noexcept
    {
        if (m_pCompositor && !(GetStyle() & DES_PARENT_COMP))// OPTIMIZATION
        {
            m_pCompositor->TransformPoint(pt, bNormalToComposited);
            return;
        }
        CElement* pTrans[16]{};
        auto pp = pTrans;
        auto pEle{ this };
        do
        {
            const auto pCompositor = pEle->m_pCompositor;
            if (pCompositor)
            {
                *pp++ = pEle;
                if (!(pEle->GetStyle() & DES_PARENT_COMP))
                    break;
                pEle = pEle->EtParent();
            }
            else if (pEle->GetStyle() & DES_PARENT_COMP)
            {
                const auto pAncestor = pEle->CompGetFirstCompositedAncestor();
                if (pAncestor)
                {
                    *pp++ = pAncestor;
                    pEle = pAncestor->EtParent();
                }
                else
                    break;
            }
            else
                break;
        } while (pEle);

        ElementToClient(pt);
        --pp;
        for (; pp >= pTrans; --pp)
        {
            pEle = *pp;
            if (!pEle)// IntelliSense
                break;
            const auto pCompositor = pEle->m_pCompositor;
            if (pCompositor)
            {
                pEle->ClientToElement(pt);
                pCompositor->TransformPoint(pt, bNormalToComposited);
                pEle->ElementToClient(pt);
            }
            else if (pEle->GetStyle() & DES_PARENT_COMP)
            {
                const auto pAncestor = pEle->CompGetFirstCompositedAncestor();
                pAncestor->ClientToElement(pt);
                pAncestor->CompTransformCoordinate(pt, bNormalToComposited);
                pAncestor->ElementToClient(pt);
            }
        }
        ClientToElement(pt);
    }

    HRESULT CompUpdateCacheBitmap(float cx, float cy) noexcept;

    EckInline void CompInvalidateCacheBitmap() noexcept
    {
        if (m_pCompositor)
            m_pCompositor->EleInvalidateCacheBitmap();
    }

    EckInlineCe void CompMarkDirty() noexcept
    {
        if (m_pCompositor)
            __super::SetStyle(__super::GetStyle() | DESP_COMP_CONTENT_INVALID);
    }

    void CompMarkChildrenParentComposited(bool bAdd) noexcept
    {
        auto pEle = EtFirstChild();
        while (pEle)
        {
            if (bAdd)
                pEle->SetStyle(pEle->GetStyle() | DES_PARENT_COMP);
            else
                pEle->SetStyle(pEle->GetStyle() & ~DES_PARENT_COMP);
            pEle->CompMarkChildrenParentComposited(bAdd);
            pEle = pEle->EtNext();
        }
    }

    EckInlineNdCe auto& CompGetCacheBitmap() const noexcept { return m_pCompositor->EleGetCacheBitmap(); }

    TmResult TmGenericDrawBackground(
        const SimpleStyle* pStyle,
        const D2D1_RECT_F& rc) const noexcept;

    void DbgDrawFrame() const noexcept;
};

class CDuiWindow : public UiBasic::CElementContainer<CElement>
{
    friend class CElement;
public:
    struct RENDER_STOCK
    {
        ComPtr<ID2D1SolidColorBrush> pBrush{};
        ComPtr<ID2D1Bitmap1> pCacheBitmap{};
        UINT cxCache{}, cyCache{};

        void Clear() noexcept
        {
            pBrush.Clear();
            pCacheBitmap.Clear();
            cxCache = cyCache = 0;
        }
    };
private:
    constexpr static int TickInterval = 16;

    struct EXPAND_ITEM
    {
        CElement* pEle;
        Kw::Rect rcExpand;
        bool bCombined;
        bool bVisible;
    };

#ifdef _DEBUG
    CPcg32 m_Pcg{};
#endif

    std::vector<EXPAND_ITEM> m_vCeEle{};
    std::vector<ITimeLine*> m_vTimeLine{};
    CMessageTimer m_MsgTimer{};

    Kw::Rect m_rcInvalid{};// 注意可能超出客户区
    CEasyD2D m_D2D{};

    // DComposition呈现使用
    IDCompositionDevice* m_pDcDevice;
    IDCompositionTarget* m_pDcTarget;   // DCompositionVisual不使用
    IDCompositionVisual* m_pDcVisual;   // 根视觉对象
    // 根视觉对象的内容，DCompositionVisual下仅此字段是由自身创建的
    IDCompositionSurface* m_pDcSurface;
    // 窗口渲染目标呈现使用
    ID2D1HwndRenderTarget* m_pRtHwnd;
    // 分层窗口使用
    ID2D1GdiInteropRenderTarget* m_pGdiInterop;
    // 翻转交换链使用
    HANDLE m_hEvtSwapChain;             // 交换链事件对象

    RENDER_STOCK m_Stock{};

    ARGB m_argbAccent{ 0xFF'66CCFF };
    ARGB m_argbBack{ 0xFF'000000 };

    USHORT m_cLockUpdate{};

    PresentMode m_ePresentMode{ PresentMode::FlipSwapChain };
    BYTE m_cFlipBuffer{ 2 };

    BITBOOL m_bAutoTheme : 1{ true };
    BITBOOL m_bAutoThemeAccent : 1{ true };
    BITBOOL m_bDbgDrawCompRect : 1{};

    BITBOOL m_bFullUpdate : 1{ true };  // 当前是否需要完全重绘
    BITBOOL m_bWaitSwapChain : 1{};

    void CeAdd(CElement* pEle) noexcept
    {
        auto& v = m_vCeEle;
        EckAssert(std::find_if(v.begin(), v.end(),
            [=](const EXPAND_ITEM& e) {return e.pEle == pEle; }) == v.end());
        v.emplace_back(pEle);
    }
    void CeRemove(CElement* pEle) noexcept
    {
        auto& v = m_vCeEle;
        for (auto it = v.begin(); it != v.end(); ++it)
        {
            if (it->pEle == pEle)
            {
                v.erase(it);
                return;
            }
        }
        EckAssert(false);// 未找到匹配元素
    }
    void CeUnion(_Inout_ Kw::Rect& rcInClient) noexcept
    {
        if (m_vCeEle.empty())
            return;
        bool bChanged{};
        for (auto& e : m_vCeEle)
        {
            if (!(e.bVisible = e.pEle->IsVisible()))
                continue;
            const auto rcElem = e.pEle->GetWholeRectInClient();
            if (IsRectsIntersect(rcElem, rcInClient))
            {
                if (e.pEle->GetStyle() & DES_CONTENT_EXPAND)
                    UnionRect(rcInClient, rcInClient, rcElem);
                else
                    e.pEle->CallEvent(EWM_QUERY_EXPAND_RECT, (WPARAM)&rcInClient, 0);
                e.bCombined = bChanged = true;
            }
            else
                e.bCombined = false;
        }
        bChanged = bChanged && m_vCeEle.size() > 1;
        while (bChanged)
        {
            bChanged = false;
            for (auto& e : m_vCeEle)
            {
                if (!e.bVisible)
                    continue;
                if ((e.pEle->GetStyle() & DES_CONTENT_EXPAND) && e.bCombined)
                    continue;
                const auto rcElem = e.pEle->GetWholeRectInClient();
                if (IsRectsIntersect(rcElem, rcInClient))
                {
                    e.bCombined = true;
                    if (e.pEle->GetStyle() & DES_CONTENT_EXPAND)
                    {
                        UnionRect(rcInClient, rcInClient, rcElem);
                        bChanged = true;
                    }
                    else
                    {
                        const auto rcOld{ rcInClient };
                        e.pEle->CallEvent(EWM_QUERY_EXPAND_RECT, (WPARAM)&rcInClient, 0);
                        bChanged = !EqualRect(rcInClient, rcOld);
                    }
                }
            }
        }
    }

    void CcCreateBrush() noexcept
    {
        RdGetDC()->CreateSolidColorBrush({}, m_Stock.pBrush.AtClear());
    }

    void RdpRenderTree(CElement* pEle, const Kw::Rect& rc, Detail::PAINT_EXTRA* pExtra) noexcept
    {
        const auto pDC = RdGetDC();
        Kw::Rect rcClip;// 相对客户区
        ComPtr<ID2D1Image> pOldTarget{};
        COMP_RENDER_INFO cri;
        D2D1_MATRIX_3X2_F Mat;
        while (pEle)
        {
            const auto rcEle = pEle->GetRectInClient();
            const auto uStyle = pEle->GetStyle();
            if (!(uStyle & DES_VISIBLE) || (uStyle & DES_NO_REDRAW) ||
                IsRectEmpty(rcEle))
                goto NextElement;
            if ((pEle->GetCompositor() &&
                !(uStyle & DES_COMP_NO_REDIRECTION) &&
                IsRectsIntersect(pEle->GetWholeRectInClient(), rc)))
                rcClip = rcEle;
            else if (!IntersectRect(rcClip, rcEle, rc))
                goto NextElement;

            if (pEle->GetCompositor())
            {
                cri.pEle = pEle;
                cri.pDC = RdGetDC();
                cri.rcDst = Kw::MakeD2DRectF(pEle->GetViewRect());
                if (uStyle & DES_COMP_NO_REDIRECTION)
                    pEle->GetCompositor()->PreRender(cri);
                else
                {
                    if (!(uStyle & DESP_COMP_CONTENT_INVALID) &&
                        pEle->CompGetCacheBitmap().Get())
                        goto SkipCompReRender;
                    pDC->Flush();
                    pDC->GetTarget(pOldTarget.AtClear());
                    pEle->CompUpdateCacheBitmap(
                        rcEle.right - rcEle.left,
                        rcEle.bottom - rcEle.top);
                    pDC->GetTransform(&Mat);

                    pDC->SetTarget(pEle->CompGetCacheBitmap().Get());
                    const auto rcValid = pEle->CompGetCacheBitmap().GetActualSourceRect();
                    pDC->SetTransform(D2D1::Matrix3x2F::Translation(
                        rcValid.left - rcEle.left,
                        rcValid.top - rcEle.top));

                    pDC->PushAxisAlignedClip(
                        Kw::MakeD2DRectF(rcEle), D2D1_ANTIALIAS_MODE_ALIASED);
                    pDC->Clear({});
                    pDC->PopAxisAlignedClip();
                }
            }
            pExtra->prcClipInClient = (D2D1_RECT_F*)&rcClip;
            pEle->CallEvent(WM_PAINT, 0, (LPARAM)pExtra);
            if (pEle->GetCompositor())
            {
                RdpRenderTree(pEle->EtFirstChild(), rcClip, pExtra);
                if (!(uStyle & DES_COMP_NO_REDIRECTION))
                {
                    pDC->Flush();
                    pDC->SetTarget(pOldTarget.Get());
                }
            SkipCompReRender:
                cri.pBitmap = pEle->CompGetCacheBitmap().Get();
                if (pEle->GetStyle() & DES_OWNER_COMP_CACHE)
                    cri.rcSrc = pEle->CompGetCacheBitmap().GetActualSourceRect();
                else
                    cri.rcSrc = Kw::MakeD2DRectF(pEle->GetViewRect());

                pDC->SetTransform(
                    Mat *
                    D2D1::Matrix3x2F::Translation(rcEle.left, rcEle.top));
                if (uStyle & DES_FILTER)
                {
                    RENDER_EVENT re
                    {
                        .Filter =
                        {
                            .rcClipInClient = Kw::MakeD2DRectF(rcClip),
                            .ox = pExtra->ox,
                            .oy = pExtra->oy
                        }
                    };
                    IntersectRect(
                        re.Filter.rcClipInClient,
                        re.Filter.rcClipInClient,
                        pEle->CompGetCompositedRect());
                    OnRenderEvent(RE_FILTER, re);
                }

                pEle->GetCompositor()->PostRender(cri);
                pDC->SetTransform(Mat);
#ifdef _DEBUG
                if (m_bDbgDrawCompRect)
                {
                    const auto pBrush = CcGetBrush();
                    pBrush->SetColor(D2D1::ColorF{ D2D1::ColorF::Aqua });
                    pDC->DrawRectangle(pEle->CompGetCompositedRect(), pBrush);

                    pBrush->SetColor(D2D1::ColorF{ D2D1::ColorF::Green });
                    pDC->DrawRectangle(pEle->CompGetRealCompositedRect(), pBrush);

                    pBrush->SetColor(D2D1::ColorF{ D2D1::ColorF::Orange });
                    pDC->DrawRectangle(pEle->GetRectInClientD2D(), pBrush);
                }
#endif
            }
            else
                RdpRenderTree(pEle->EtFirstChild(), rcClip, pExtra);
        NextElement:
            pEle = pEle->EtNext();
        }
    }

    void RdpRender_DComposition(const Kw::Rect& rc) noexcept
    {
        EckAssert(m_ePresentMode == PresentMode::DCompositionSurface ||
            m_ePresentMode == PresentMode::DCompositionVisual);

        const auto pDC = RdGetDC();

        RENDER_EVENT Evt;
        LRESULT rer;
        ComPtr<IDXGISurface1> pDxgiSurface;

        RECT rcDirtyPixel;
        {
            auto rcDirtyF{ rc };
            LogicalToPixel(rcDirtyF);
            CeilRect(rcDirtyF, rcDirtyPixel);
        }

        // --

        Evt.QueryTarget.pDstSurface = nullptr;
        Evt.QueryTarget.ptOffset = {};
        Evt.QueryTarget.prcDirty = &rcDirtyPixel;
        rer = OnRenderEvent(RE_QUERY_TARGET, Evt);
        const auto bRedirection = !!(rer & RER_REDIRECTION);
        if (bRedirection)
        {
            pDxgiSurface.Attach(Evt.QueryTarget.pDstSurface);
            Evt.PreRender.ptOffset = Evt.QueryTarget.ptOffset;
        }
        else
        {
            m_pDcSurface->BeginDraw(
                m_bFullUpdate ? nullptr : &rcDirtyPixel,
                IID_PPV_ARGS(&pDxgiSurface),
                &Evt.PreRender.ptOffset);
        }

        // --

        const D2D1_BITMAP_PROPERTIES1 BitmapProperty
        {
            { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED },
            (float)GetUserDpi(),
            (float)GetUserDpi(),
            D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
            nullptr
        };

        ComPtr<ID2D1Bitmap1> pBitmap;
        pDC->CreateBitmapFromDxgiSurface(pDxgiSurface.Get(), &BitmapProperty, &pBitmap);
        pDC->SetTarget(pBitmap.Get());
        pDC->BeginDraw();
        pDC->SetTransform(D2D1::Matrix3x2F::Identity());

        Evt.PreRender.pDstSurface = pDxgiSurface.Get();
        Evt.PreRender.prcDirty = &rcDirtyPixel;
        rer = OnRenderEvent(RE_PRERENDER, Evt);
        const auto bPostRender = !!(rer & RER_POST_RENDER);

        Evt.PreRender.ptOffset.x -= rcDirtyPixel.left;
        Evt.PreRender.ptOffset.y -= rcDirtyPixel.top;

        // --

        Kw::Rect rcDirtyInSurface;
        rcDirtyInSurface = Kw::MakeRect(rcDirtyPixel);
        OffsetRect(
            rcDirtyInSurface,
            (float)Evt.PreRender.ptOffset.x,
            (float)Evt.PreRender.ptOffset.y);
        PixelToLogical(rcDirtyInSurface);

        // 画背景
        if (!(rer & RER_NO_FILLBACK))
        {
            if (m_bFullUpdate)
                ++rcDirtyInSurface.right, ++rcDirtyInSurface.bottom;

            RENDER_EVENT EvtFill;
            EvtFill.FillBack.rc = MakeD2DRectF(rcDirtyInSurface);
            OnRenderEvent(RE_FILLBACK, EvtFill);

            if (m_bFullUpdate)
                --rcDirtyInSurface.right, --rcDirtyInSurface.bottom;
        }

        auto rcDirtyLogical{ rcDirtyInSurface };
        const D2D1_POINT_2F ptOffsetLogical
        {
            PixelToLogical((float)Evt.PreRender.ptOffset.x),
            PixelToLogical((float)Evt.PreRender.ptOffset.y)
        };
        OffsetRect(rcDirtyLogical, -ptOffsetLogical.x, -ptOffsetLogical.y);
        CeilRect(rcDirtyLogical);

        Detail::PAINT_EXTRA Extra;
        Extra.ox = ptOffsetLogical.x;
        Extra.oy = ptOffsetLogical.y;

        pDC->PushAxisAlignedClip(
            Kw::MakeD2DRectF(rcDirtyInSurface), D2D1_ANTIALIAS_MODE_ALIASED);
        pDC->SetTransform(D2D1::Matrix3x2F::Translation(Extra.ox, Extra.oy));
        RdpRenderTree(EtFirstChild(), rcDirtyLogical, &Extra);
        pDC->PopAxisAlignedClip();

#ifdef _DEBUG
        if (DbgGetDrawDirtyRect())
        {
            ComPtr<ID2D1SolidColorBrush> pBrush;
            InflateRect(rcDirtyLogical, -1.f, -1.f);
            pDC->SetTransform(D2D1::Matrix3x2F::Identity());
            pDC->CreateSolidColorBrush(D2D1::ColorF{ m_Pcg.Next() | 0xFF000000 }, &pBrush);
            pDC->DrawRectangle(MakeD2DRectF(rcDirtyLogical), pBrush.Get(), 2.f);
        }
#endif // _DEBUG
        if (bPostRender)
            OnRenderEvent(RE_POSTRENDER, Evt);
        pDC->EndDraw();
        if (!bRedirection)
            m_pDcSurface->EndDraw();
        pDC->SetTarget(nullptr);

        if (m_ePresentMode == PresentMode::DCompositionVisual)
            OnRenderEvent(RE_COMMIT, Evt);
        else
            m_pDcDevice->Commit();
    }

    void RdpRender(const Kw::Rect& rc, _Out_opt_ RECT* prcPixel = nullptr) noexcept
    {
        const auto pDC = RdGetDC();
        switch (m_ePresentMode)
        {
        case PresentMode::BitBltSwapChain:
        case PresentMode::FlipSwapChain:
        case PresentMode::WindowRenderTarget:
        case PresentMode::UpdateLayeredWindow:
        case PresentMode::DCompositionSwapChain:
        {
            pDC->BeginDraw();
            pDC->SetTransform(D2D1::Matrix3x2F::Identity());

            auto rcDirty{ rc };
            LogicalToPixel(rcDirty);
            CeilRect(rcDirty);

            const RECT rcPixel{ MakeRect(rcDirty) };
            if (prcPixel)
                *prcPixel = rcPixel;

            PixelToLogical(rcDirty);
            CeilRect(rcDirty);

            RENDER_EVENT Evt;
            LRESULT rer;

            Evt.PreRender.pDstSurface = nullptr;
            Evt.PreRender.ptOffset = {};
            Evt.PreRender.prcDirty = &rcPixel;
            rer = OnRenderEvent(RE_PRERENDER, Evt);
            const auto bPostRender = !!(rer & RER_POST_RENDER);
            if (!(rer & RER_NO_FILLBACK))
            {
                if (m_bFullUpdate)
                    ++rcDirty.right, ++rcDirty.bottom;

                RENDER_EVENT EvtFill;
                EvtFill.FillBack.rc = MakeD2DRectF(rcDirty);
                OnRenderEvent(RE_FILLBACK, EvtFill);

                if (m_bFullUpdate)
                    --rcDirty.right, --rcDirty.bottom;
            }

            Detail::PAINT_EXTRA Extra{};
            pDC->PushAxisAlignedClip(
                Kw::MakeD2DRectF(rcDirty), D2D1_ANTIALIAS_MODE_ALIASED);
            RdpRenderTree(EtFirstChild(), rcDirty, &Extra);
            pDC->PopAxisAlignedClip();

            if (m_ePresentMode == PresentMode::UpdateLayeredWindow)
            {
                HDC hDC;
                auto hr = m_pGdiInterop->GetDC(D2D1_DC_INITIALIZE_MODE_COPY, &hDC);
#ifdef _DEBUG
                if (FAILED(hr))
                {
                    EckDbgPrintFormatMessage(hr);
                    EckDbgBreak();
                }
#endif
                const SIZE Size{ GetClientWidth(), GetClientHeight() };
                constexpr POINT ptSrc{};
                const UPDATELAYEREDWINDOWINFO ulwi
                {
                    .cbSize = sizeof(ulwi),
                    .psize = &Size,
                    .hdcSrc = hDC,
                    .pptSrc = &ptSrc,
                    .pblend = &BlendFunctionAlpha,
                    .dwFlags = ULW_ALPHA,
                    .prcDirty = m_bFullUpdate ? nullptr : &rcPixel,
                };
                UpdateLayeredWindowIndirect(Handle, &ulwi);
                constexpr RECT rcEmpty{};
                hr = m_pGdiInterop->ReleaseDC(&rcEmpty);
#ifdef _DEBUG
                if (FAILED(hr))
                {
                    EckDbgPrintFormatMessage(hr);
                    EckDbgBreak();
                }
#endif
            }
            if (bPostRender)
                OnRenderEvent(RE_POSTRENDER, Evt);
            pDC->EndDraw();
        }
        return;
        case PresentMode::DCompositionSurface:
        case PresentMode::DCompositionVisual:
            RdpRender_DComposition(rc);
            break;
        }
        if (prcPixel)
            *prcPixel = {};
    }

    void RdpCreateGdiInteropBitmap(UINT cx, UINT cy, float fDpi) noexcept
    {
        EckAssert(m_ePresentMode == PresentMode::UpdateLayeredWindow);
        const D2D1_BITMAP_PROPERTIES1 BitmapProp
        {
            { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED },
            fDpi, fDpi,
            EZD2D_PARAM::DefaultBitmapOptions | D2D1_BITMAP_OPTIONS_GDI_COMPATIBLE,
        };
        RdGetDC()->CreateBitmap(
            { cx, cy },
            nullptr, 0, BitmapProp,
            m_D2D.GetBitmap().AtClear());
        RdGetDC()->SetTarget(m_D2D.GetBitmap().Get());
    }

    void RdReSize() noexcept
    {
        m_bFullUpdate = true;
        const auto cx = (UINT)std::max(GetClientWidth(), 8);
        const auto cy = (UINT)std::max(GetClientHeight(), 8);
        const auto fDpi = (float)GetUserDpi();
        switch (m_ePresentMode)
        {
        case PresentMode::BitBltSwapChain:
            m_D2D.ReSizeSwapChain(
                1,
                cx, cy,
                fDpi,
                0,
                D2D1_ALPHA_MODE_PREMULTIPLIED);
            break;
        case PresentMode::FlipSwapChain:
        case PresentMode::DCompositionSwapChain:
            m_D2D.ReSizeSwapChain(
                m_cFlipBuffer,
                cx, cy,
                fDpi,
                DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT,
                D2D1_ALPHA_MODE_PREMULTIPLIED);
            break;
        case PresentMode::DCompositionSurface:
        case PresentMode::DCompositionVisual:
        {
            IDCompositionSurface* pDcSurface{};
            m_pDcDevice->CreateSurface(cx, cy,
                DXGI_FORMAT_B8G8R8A8_UNORM,
                DXGI_ALPHA_MODE_PREMULTIPLIED,
                &pDcSurface);
            m_pDcVisual->SetContent(pDcSurface);
            if (m_pDcSurface)
                m_pDcSurface->Release();
            m_pDcSurface = pDcSurface;
        }
        break;
        case PresentMode::WindowRenderTarget:
            m_pRtHwnd->Resize({ cx, cy });
            break;
        case PresentMode::UpdateLayeredWindow:
            RdpCreateGdiInteropBitmap(cx, cy, fDpi);
            break;
        default:
            ECK_UNREACHABLE;
        }
    }

    void RdSetUserDpi() noexcept
    {
        CcDeleteBitmap();
        m_bFullUpdate = true;
        RdGetDC()->SetDpi((float)GetUserDpi(), (float)GetUserDpi());
    }

    void RdInitialize() noexcept
    {
        const auto cx = (UINT)std::max(GetClientWidth(), 8);
        const auto cy = (UINT)std::max(GetClientHeight(), 8);
        const auto fDpi = (float)GetUserDpi();
        switch (m_ePresentMode)
        {
        case PresentMode::BitBltSwapChain:
        {
            auto Param = EZD2D_PARAM::MakeBitBlit(Handle, cx, cy, fDpi);
            Param.eBitmapAlphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
            m_D2D.Create(Param);
        }
        break;
        case PresentMode::FlipSwapChain:
        {
            auto Param = EZD2D_PARAM::MakeFlip(Handle, cx, cy, fDpi);
            Param.eBitmapAlphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
            Param.uFlags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
            Param.cBuffer = m_cFlipBuffer;
            m_D2D.Create(Param);
            ComPtr<IDXGISwapChain2> pSwapChain2;
            m_D2D.GetSwapChain().As(pSwapChain2);
            if (pSwapChain2)
            {
                pSwapChain2->SetMaximumFrameLatency(1);
                m_hEvtSwapChain = pSwapChain2->GetFrameLatencyWaitableObject();
            }
        }
        break;
        case PresentMode::DCompositionSurface:
        {
            m_D2D.CreateDeviceContext();
            DCompositionCreateDevice3(g_pDxgiDevice, IID_PPV_ARGS(&m_pDcDevice));
            m_pDcDevice->CreateTargetForHwnd(Handle, true, &m_pDcTarget);
            m_pDcDevice->CreateVisual(&m_pDcVisual);
            m_pDcDevice->CreateSurface(cx, cy,
                DXGI_FORMAT_B8G8R8A8_UNORM,
                DXGI_ALPHA_MODE_PREMULTIPLIED,
                &m_pDcSurface);
            m_pDcVisual->SetContent(m_pDcSurface);
            m_pDcTarget->SetRoot(m_pDcVisual);
            m_pDcVisual->SetOffsetX(0.f);
            m_pDcVisual->SetOffsetY(0.f);
            m_pDcDevice->Commit();
        }
        break;
        case PresentMode::WindowRenderTarget:
        {
            D2D1_RENDER_TARGET_PROPERTIES RtProp;
            RtProp.type = D2D1_RENDER_TARGET_TYPE_DEFAULT;
            RtProp.pixelFormat = { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED };
            RtProp.dpiX = RtProp.dpiY = fDpi;
            RtProp.usage = D2D1_RENDER_TARGET_USAGE_NONE;
            RtProp.minLevel = D2D1_FEATURE_LEVEL_DEFAULT;
            D2D1_HWND_RENDER_TARGET_PROPERTIES HwRtProp;
            HwRtProp.hwnd = Handle;
            HwRtProp.pixelSize = { cx, cy };
            HwRtProp.presentOptions = D2D1_PRESENT_OPTIONS_IMMEDIATELY;
            g_pD2DFactory->CreateHwndRenderTarget(RtProp, HwRtProp, &m_pRtHwnd);
            const auto hr = m_pRtHwnd->QueryInterface(m_D2D.GetDC().AtClear());
            EckAssert(SUCCEEDED(hr));
        }
        break;
        case PresentMode::DCompositionVisual:
        {
            m_D2D.CreateDeviceContext();
            m_pDcDevice->CreateSurface(cx, cy,
                DXGI_FORMAT_B8G8R8A8_UNORM,
                DXGI_ALPHA_MODE_PREMULTIPLIED,
                &m_pDcSurface);
            m_pDcVisual->SetContent(m_pDcSurface);
            m_pDcVisual->SetOffsetX(0.f);
            m_pDcVisual->SetOffsetY(0.f);
            RENDER_EVENT e;
            OnRenderEvent(RE_COMMIT, e);
        }
        break;
        case PresentMode::UpdateLayeredWindow:
        {
            m_D2D.CreateDeviceContext();
            RdGetDC()->QueryInterface(&m_pGdiInterop);
            RdpCreateGdiInteropBitmap(cx, cy, fDpi);
        }
        break;
        case PresentMode::DCompositionSwapChain:
        {
            auto Param = EZD2D_PARAM::MakeFlip(Handle, cx, cy, fDpi);
            Param.eBitmapAlphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
            Param.uFlags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
            Param.cBuffer = m_cFlipBuffer;
            Param.uAlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
            Param.uScaling = DXGI_SCALING_STRETCH;
            m_D2D.CreateComposition(Param);
            ComPtr<IDXGISwapChain2> pSwapChain2;
            m_D2D.GetSwapChain().As(pSwapChain2);
            if (pSwapChain2)
            {
                pSwapChain2->SetMaximumFrameLatency(1);
                m_hEvtSwapChain = pSwapChain2->GetFrameLatencyWaitableObject();
            }
            DCompositionCreateDevice3(g_pDxgiDevice, IID_PPV_ARGS(&m_pDcDevice));
            m_pDcDevice->CreateTargetForHwnd(Handle, true, &m_pDcTarget);
            m_pDcDevice->CreateVisual(&m_pDcVisual);
            m_pDcVisual->SetContent(m_D2D.GetSwapChain().Get());
            m_pDcTarget->SetRoot(m_pDcVisual);
            m_pDcVisual->SetOffsetX(0.f);
            m_pDcVisual->SetOffsetY(0.f);
            m_pDcDevice->Commit();
        }
        break;
        default:
            ECK_UNREACHABLE;
        }
        const auto pDC = RdGetDC();
        pDC->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        if (m_ePresentMode != PresentMode::WindowRenderTarget)
            pDC->SetDpi((float)GetUserDpi(), (float)GetUserDpi());

        m_bFullUpdate = true;
        m_rcInvalid = { 0, 0, GetClientWidthLogical(), GetClientHeightLogical() };
        CcCreateBrush();
    }
    void RdUninitialize() noexcept
    {
        m_D2D.Clear();
        switch (m_ePresentMode)
        {
        case PresentMode::FlipSwapChain:
            if (m_hEvtSwapChain)
            {
                NtClose(m_hEvtSwapChain);
                m_hEvtSwapChain = nullptr;
            }
            break;
        case PresentMode::WindowRenderTarget:
            SafeReleaseAssert0(m_pRtHwnd);
            break;
        case PresentMode::DCompositionSurface:
            SafeReleaseAssert0(m_pDcTarget);
            SafeReleaseAssert0(m_pDcSurface);
            SafeReleaseAssert0(m_pDcVisual);
            m_pDcDevice->Commit();// 冲洗所有清理操作
            m_pDcDevice->WaitForCommitCompletion();
            SafeReleaseAssert0(m_pDcDevice);
            break;
        case PresentMode::DCompositionVisual:
            SafeRelease(m_pDcSurface);
            SafeRelease(m_pDcVisual);
            m_pDcDevice->Commit();// 冲洗所有清理操作
            m_pDcDevice->WaitForCommitCompletion();
            SafeRelease(m_pDcDevice);// 外部对象可能未清理完成
            break;
        case PresentMode::UpdateLayeredWindow:
            SafeReleaseAssert0(m_pGdiInterop);
            break;
        }
    }

    // 若仍存在活动的时间线，返回TRUE
    bool KctClockTick() noexcept
    {
        RdLockUpdate();
        bool bActiveTimeLine{};
        for (const auto e : m_vTimeLine)
        {
            if (e->TlIsValid())
                e->TlTick(TickInterval);
            if (!bActiveTimeLine && e->TlIsValid())
                bActiveTimeLine = true;
        }

        if (!bActiveTimeLine)
            m_MsgTimer.Pause();
        RdUnlockUpdate();
        return bActiveTimeLine;
    }

    void KctInitialize() noexcept
    {
        m_MsgTimer.SetTargetWindow(Handle);
        m_MsgTimer.SetMessageValue(WM_TICK);
        m_MsgTimer.SetInterval(TickInterval);
    }

    void KctShutdown() noexcept
    {
        m_MsgTimer.Stop();
        m_vTimeLine.clear();
    }
public:
    ECK_W_CREATE;
    // 一般不覆写此方法
    HWND Create(PCWSTR pszText, DWORD uStyle, DWORD dwExStyle,
        int x, int y, int cx, int cy, HWND hParent,
        HMENU hMenu, void* pParam = nullptr) noexcept override
    {
        if (m_ePresentMode == PresentMode::FlipSwapChain ||
            m_ePresentMode == PresentMode::DCompositionSurface ||
            m_ePresentMode == PresentMode::DCompositionVisual ||
            m_ePresentMode == PresentMode::DCompositionSwapChain)
            dwExStyle |= WS_EX_NOREDIRECTIONBITMAP;
        else if (m_ePresentMode == PresentMode::UpdateLayeredWindow)
            dwExStyle |= WS_EX_LAYERED;
        return NativeCreate(dwExStyle, WCN_DUIHOST, pszText, uStyle,
            x, y, cx, cy, hParent, hMenu, g_hInstance, pParam);
    }

    LRESULT OnMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) noexcept override
    {
        switch (uMsg)
        {
        case WM_TICK:
            if (m_bWaitSwapChain)
                NtWaitForSingleObject(m_hEvtSwapChain, false, nullptr);
            KctClockTick();
            return 0;

        case WM_PAINT:
        {
            if (m_ePresentMode == PresentMode::BitBltSwapChain ||
                m_ePresentMode == PresentMode::WindowRenderTarget)
            {
                RECT rcInvalid;
                GetUpdateRect(Handle, &rcInvalid, false);
                ValidateRect(Handle, nullptr);
                Kw::Rect rcF{ Kw::MakeRect(rcInvalid) };
                PixelToLogical(rcF);
                RdInvalidate(rcF);
            }
            else
                ValidateRect(Handle, nullptr);
        }
        return 0;

        case WM_SIZE:
        {
            const auto lResult = __super::OnMessage(uMsg, wParam, lParam);
            RdReSize();
            RdRenderAndPresent();
            return lResult;
        }
        break;

        case WM_COMMAND:// 应用程序可能需要使用菜单
            EtBroadcastEvent(uMsg, wParam, lParam);
            return 0;

        case WM_SETTINGCHANGE:
            if (m_bAutoTheme && IsColorSchemeChangeMessage(lParam))
            {
                RdLockUpdate();
                TmSwitchTheme(ShouldAppsUseDarkMode());
                RdInvalidate(false);
                RdUnlockUpdate();
            }
            break;

        case WM_DWMCOLORIZATIONCOLORCHANGED:
            if (m_bAutoThemeAccent)
            {
                RdLockUpdate();
                TmUpdateAccentColorFromDwm();
                RdInvalidate(false);
                RdUnlockUpdate();
            }
            break;

        case WM_CREATE:
        {
            auto lResult = __super::OnMessage(uMsg, wParam, lParam);
            if (!lResult)
            {
                RdInitialize();
                KctInitialize();
                if (m_bAutoThemeAccent)
                    TmUpdateAccentColorFromDwm();
            }
            return lResult;
        }
        break;

        case WM_DESTROY:
            KctShutdown();
            RdUninitialize();
            break;
        }

        return __super::OnMessage(uMsg, wParam, lParam);
    }

    virtual LRESULT OnRenderEvent(UINT uMsg, RENDER_EVENT& e) noexcept
    {
        if (uMsg == RE_FILLBACK)
        {
            const auto pDC = RdGetDC();
            pDC->PushAxisAlignedClip(e.FillBack.rc, D2D1_ANTIALIAS_MODE_ALIASED);
            pDC->Clear(ArgbToD2DColorF(m_argbBack));
            pDC->PopAxisAlignedClip();
        }
        return RER_NONE;
    }

    void SetUserDpi(int iDpi) noexcept
    {
        const auto iOld = GetUserDpi();
        __super::SetUserDpi(iDpi);
        if (IsValid())
        {
            RdSetUserDpi();
            EtBroadcastEvent(WM_DPICHANGED, iOld, 0);
        }
    }

    void KctStartTimer() noexcept { m_MsgTimer.Start(); }

    void KctWake() noexcept { m_MsgTimer.Resume(); }

    EckInline void KctRegisterTimeLine(ITimeLine* pTl) noexcept
    {
        m_vTimeLine.emplace_back(pTl);
    }
    EckInline void KctUnregisterTimeLine(ITimeLine* pTl) noexcept
    {
        const auto it = std::find(m_vTimeLine.begin(), m_vTimeLine.end(), pTl);
        if (it != m_vTimeLine.end())
            m_vTimeLine.erase(it);
    }

    // 必须在创建窗口之前调用
    EckInline void RdSetPresentMode(PresentMode ePresentMode) noexcept
    {
        EckAssert(!IsValid());
        m_ePresentMode = ePresentMode;
    }
    EckInlineNdCe PresentMode RdGetPresentMode() const noexcept { return m_ePresentMode; }

    // 必须在创建窗口之前调用
    EckInline void RdSetFlipSwapChainBufferCount(UINT c) noexcept
    {
        EckAssert(!IsValid());
        EckAssert(c >= 2 && c <= 16);
        m_cFlipBuffer = (BYTE)c;
    }
    EckInlineNdCe UINT RdGetFlipSwapChainBufferCount() const noexcept
    {
        return m_cFlipBuffer;
    }

    EckInlineNdCe ID2D1Bitmap1* CcGetBitmap() const noexcept { return m_Stock.pCacheBitmap.Get(); }

    void CcReserveBitmap(UINT cxPixel, UINT cyPixel) noexcept
    {
        if (cxPixel > m_Stock.cxCache || cyPixel > m_Stock.cyCache)
        {
            m_Stock.cxCache = cxPixel;
            m_Stock.cyCache = cyPixel;
            RdCreateBitmap(cxPixel, cyPixel, m_Stock.pCacheBitmap.SelfClear());
        }
    }
    void CcReserveBitmapLogical(float cx, float cy) noexcept
    {
        CcReserveBitmap(Ceil<UINT>(LogicalToPixel(cx)), Ceil<UINT>(LogicalToPixel(cy)));
    }
    void CcDeleteBitmap() noexcept
    {
        m_Stock.cxCache = m_Stock.cyCache = 0;
        m_Stock.pCacheBitmap.Clear();
    }

    ID2D1SolidColorBrush* CcSetBrushColor(const D2D1_COLOR_F& cr) noexcept
    {
        m_Stock.pBrush->SetColor(cr);
        return m_Stock.pBrush.Get();
    }
    ID2D1SolidColorBrush* CcGetBrush() const noexcept { return m_Stock.pBrush.Get(); }

    HRESULT RdCreateBitmap(int cxPixel, int cyPixel, _Out_ ID2D1Bitmap1*& pBitmap) noexcept
    {
        const D2D1_BITMAP_PROPERTIES1 Prop
        {
            { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED },
            (float)GetUserDpi(),
            (float)GetUserDpi(),
            D2D1_BITMAP_OPTIONS_TARGET
        };
        return RdGetDC()->CreateBitmap(
            D2D1::SizeU(cxPixel, cyPixel), nullptr, 0, Prop, &pBitmap);
    }
    HRESULT RdCreateBitmapLogical(float cx, float cy, _Out_ ID2D1Bitmap1*& pBitmap) noexcept
    {
        return RdCreateBitmap(
            Ceil<int>(LogicalToPixel(cx)),
            Ceil<int>(LogicalToPixel(cy)),
            pBitmap);
    }

    /// <summary>
    /// 初始化目标
    /// 使用DCompositionVisual呈现时，初始化渲染到的目标视觉对象
    /// </summary>
    /// <param name="pVisual">目标视觉对象，窗口内容渲染到此对象</param>
    /// <param name="pDevice">DComposition设备</param>
    void RdInitializeDCompositionVisual(
        _In_ IDCompositionVisual* pVisual,
        _In_ IDCompositionDevice* pDevice) noexcept
    {
        EckAssert(m_ePresentMode == PresentMode::DCompositionVisual);
        EckAssert(!m_pDcVisual && !m_pDcSurface && !m_pDcDevice);
        m_pDcVisual = pVisual;
        m_pDcVisual->AddRef();
        m_pDcDevice = pDevice;
        m_pDcDevice->AddRef();
    }

    EckInlineNdCe ID2D1DeviceContext* RdGetDC() const noexcept { return m_D2D.GetDC().Get(); }

    void RdInvalidate(const Kw::Rect& rc, bool bUpdateNow = true)
    {
        EckAssert(!IsRectEmpty(rc));
        UnionRect(m_rcInvalid, m_rcInvalid, rc);
        if (bUpdateNow)
            RdRenderAndPresent();
    }
    void RdInvalidate(bool bUpdateNow = true)
    {
        m_bFullUpdate = true;
        if (bUpdateNow)
            RdRenderAndPresent();
    }

    void RdRenderAndPresent() noexcept
    {
        if (m_cLockUpdate)
            return;
        m_bWaitSwapChain = false;
        const Kw::Rect rcClient{ 0, 0, GetClientWidthLogical(), GetClientHeightLogical() };
        Kw::Rect rc;
        if (m_bFullUpdate)
            rc = rcClient;
        else
        {
            IntersectRect(rc, m_rcInvalid, rcClient);
            if (IsRectEmpty(rc))
                return;
        }

        const auto bWantDirtyRect = !m_bFullUpdate && (
            m_ePresentMode == PresentMode::FlipSwapChain ||
            m_ePresentMode == PresentMode::BitBltSwapChain ||
            m_ePresentMode == PresentMode::DCompositionSwapChain);
        RECT rcDirtyPixel;
        RdpRender(rc, bWantDirtyRect ? &rcDirtyPixel : nullptr);

        DXGI_PRESENT_PARAMETERS pp{};
        if (bWantDirtyRect)
        {
            pp.DirtyRectsCount = 1;
            pp.pDirtyRects = &rcDirtyPixel;
        }

        switch (m_ePresentMode)
        {
        case PresentMode::FlipSwapChain:
        case PresentMode::DCompositionSwapChain:
            m_bWaitSwapChain = true;
            [[fallthrough]];
        case PresentMode::BitBltSwapChain:
            if (m_bFullUpdate)
                m_D2D.GetSwapChain()->Present(0, 0);
            else
                m_D2D.GetSwapChain()->Present1(0, 0, &pp);
            break;
        }
        m_rcInvalid = {};
        m_bFullUpdate = false;
    }

    EckInline void RdLockUpdate() noexcept { ++m_cLockUpdate; }
    EckInline void RdUnlockUpdate(bool bUpdateNow = true) noexcept
    {
        if (!--m_cLockUpdate && bUpdateNow)
            RdRenderAndPresent();
    }

    EckInlineNdCe bool RdIsFullUpdate() const noexcept { return m_bFullUpdate; }

    EckInlineNdCe ARGB RdGetBackColor() const noexcept { return m_argbBack; }
    EckInlineCe void RdSetBackColor(ARGB argb) noexcept { m_argbBack = argb; }

    void TmSwitchTheme(bool bDark) noexcept
    {
        RdLockUpdate();
        EtForEachElement(
            [&](CElement* pEle)
            {
                if (!(pEle->GetStyle() & DES_NO_AUTO_DARK))
                    if (bDark)
                        pEle->SetStyle(pEle->GetStyle() | DES_DARK_MODE);
                    else
                        pEle->SetStyle(pEle->GetStyle() & ~DES_DARK_MODE);
            });
        RdUnlockUpdate();
    }

    void TmUpdateAccentColor(ARGB argb) noexcept
    {
        m_argbAccent = argb;
        if (m_bAutoThemeAccent)
            CColorCollection::UpdateAllAccentColor(argb);
        EtBroadcastEvent(WM_DWMCOLORIZATIONCOLORCHANGED, argb, 0);
    }

    void TmUpdateAccentColorFromDwm() noexcept
    {
        TmUpdateAccentColor(GetDwmColorizationColor());
    }

    EckInlineCe ARGB TmGetAccentColor() const noexcept { return m_argbAccent; }

    EckInlineCe void TmSetAutoTheme(bool b) noexcept { m_bAutoTheme = b; }
    EckInlineCe void TmSetAutoThemeAccent(bool b) noexcept { m_bAutoThemeAccent = b; }

    EckInlineCe void DbgSetDrawCompositedRect(bool b) noexcept { m_bDbgDrawCompRect = b; }
};

inline bool CElement::Create(std::wstring_view svText, DWORD uStyle, DWORD dwExStyle,
    float x, float y, float cx, float cy, CElement* pParent,
    CDuiWindow* pWnd, int iId, PCVOID pData) noexcept
{
    if (!pWnd)
        pWnd = &pParent->GetWindow();
    m_rsText = svText;
    SetId(iId);
    __super::PreCreate({ x, y, x + cx, y + cy }, 0, pParent, pWnd);
    SetStyleWorker(uStyle);
    CallEvent(WM_CREATE, 0, (LPARAM)pData);
    __super::PostCreate();
    PostMoveSize(true, true, GetWholeRectInClient());
    return true;
}

inline void CElement::Destroy() noexcept
{
    __super::PreDestroy();
    CallEvent(WM_DESTROY, 0, 0);
    __super::PostDestroy();
    if (m_pCompositor)
    {
        CompInvalidateCacheBitmap();
        m_pCompositor = nullptr;
    }
    m_pTheme.Clear();
    m_rsText.Clear();
}

inline LRESULT CElement::OnEvent(UINT uMsg, WPARAM wParam, LPARAM lParam) noexcept
{
    switch (uMsg)
    {
    case WM_PAINT:
        if (GetStyle() & DES_BASE_BEGIN_END_PAINT)
        {
            PAINTINFO ps;
            BeginPaint(ps, wParam, lParam);
            EndPaint(ps);
        }
        return 0;
    case WM_ERASEBKGND:
        if ((GetCompositor() && !(GetStyle() & DES_COMP_NO_REDIRECTION)))
            GetDC()->Clear({});
        return true;
    case WM_SIZE:
        if (GetCompositor())
        {
            CompUpdateCompositedRect();
            CompInvalidateCacheBitmap();
        }
        break;
    }
    return __super::OnEvent(uMsg, wParam, lParam);
}

inline void CElement::InvalidateInternal(
    _In_opt_ const Kw::Rect* prcInEle,
    bool bUpdateNow,
    bool bClipToEle) noexcept
{
    if (!IsVisible())
        return;
    Kw::Rect rcTemp;
    if (!prcInEle)
        rcTemp = GetWholeRectInClient();
    else if (GetStyle() & DES_CONTENT_EXPAND)
    {
        if (bClipToEle)
            rcTemp = GetWholeRectInClient();
        else
        {
            rcTemp = *prcInEle;
            ElementToClient(rcTemp);
            UnionRect(rcTemp, rcTemp, GetWholeRectInClient());
        }
    }
    else
    {
        rcTemp = *prcInEle;
        ElementToClient(rcTemp);
        if (bClipToEle)
            IntersectRect(rcTemp, rcTemp, GetWholeRectInClient());
    }
    if (IsRectEmpty(rcTemp))
        return;
    if (!(GetStyle() & DES_COMP_NO_REDIRECTION) &&
        ((GetStyle() & DES_PARENT_COMP) || GetCompositor()))
    {
        auto pEle = this;
        do
        {
            pEle->CompMarkDirty();
        } while ((pEle = pEle->EtParent()));
    }
    GetWindow().CeUnion(rcTemp);
    GetWindow().RdInvalidate(rcTemp, bUpdateNow);
}

inline void CElement::BeginPaint(_Out_ PAINTINFO& ps, WPARAM, LPARAM lParam) noexcept
{
    const auto pExtra = (Detail::PAINT_EXTRA*)lParam;
    ps.rcClip = *pExtra->prcClipInClient;
    ps.rcClipInEle = ps.rcClip;
    ClientToElement(ps.rcClipInEle);
    ps.ox = pExtra->ox;
    ps.oy = pExtra->oy;
    if (GetStyle() & DES_NO_CLIP)
        ps.bClip = false;
    else
    {
        ps.bClip = true;
        GetDC()->PushAxisAlignedClip(pExtra->prcClipInClient, D2D1_ANTIALIAS_MODE_ALIASED);
    }
}

inline void CElement::PostMoveSize(bool bSize, bool bMove, const Kw::Rect& rcOld) noexcept
{
    if (bSize)
    {
        if (m_pCompositor && CompGetCacheBitmap().Get())
        {
            const auto rcValid = CompGetCacheBitmap().GetActualSourceRect();
            if (rcValid.right - rcValid.left < GetWidth() ||
                rcValid.bottom - rcValid.top < GetHeight())
                CompInvalidateCacheBitmap();
        }
        CallEvent(WM_SIZE, 0, 0);
    }
    if (bMove)
        CallEvent(WM_MOVE, 0, 0);
    Kw::Rect rc;
    UnionRect(rc, rcOld, GetWholeRectInClient());
    if (!IsRectEmpty(rc))
    {
        ClientToElement(rc);
        Invalidate(rc, true, false);
    }
}

inline void CElement::SetStyleWorker(DWORD uStyle) noexcept
{
    const auto dwOld = GetStyle();
    __super::SetStyle(uStyle);
    // 检查DES_CONTENT_EXPAND(_RECT)变动
    const auto bExpandChanged = ((dwOld ^ uStyle) & DESP_EXPANDED);
    const auto bExpand = (uStyle & DESP_EXPANDED);
    if (bExpandChanged)
        bExpand ? GetWindow().CeAdd(this) : GetWindow().CeRemove(this);
    // 检查DES_OWNER_COMP_CACHE变动
    if (((dwOld ^ uStyle) & DES_OWNER_COMP_CACHE) && GetCompositor())
        CompInvalidateCacheBitmap();
}

inline HRESULT CElement::CompUpdateCacheBitmap(float cx, float cy) noexcept
{
    if (CompGetCacheBitmap().Get())
    {
        float cxOld, cyOld;
        const auto rcValid = CompGetCacheBitmap().GetActualSourceRect();
        cxOld = rcValid.right - rcValid.left;
        cyOld = rcValid.bottom - rcValid.top;

        if (cxOld >= cx && cyOld >= cy)
            return S_FALSE;
        else
            CompInvalidateCacheBitmap();
    }

    HRESULT hr;
    const int cxPixel = Ceil<int>(LogicalToPixel((float)cx));
    const int cyPixel = Ceil<int>(LogicalToPixel((float)cy));
    CBitmap Bitmap{};
    if (GetStyle() & DES_OWNER_COMP_CACHE)
        hr = m_pCompositor->CreateCacheBitmap(cxPixel, cyPixel, Bitmap);
    else
    {
        ComPtr<ID2D1Bitmap1> pBitmap;
        hr = GetWindow().RdCreateBitmap(cxPixel, cyPixel, pBitmap.Self());
        Bitmap.Set(pBitmap.Get());
    }
    m_pCompositor->EleUpdateCacheBitmap(Bitmap);
    return hr;
}

inline TmResult CElement::TmGenericDrawBackground(
    const SimpleStyle* pStyle,
    const D2D1_RECT_F& rc) const noexcept
{
    const auto pDC = GetDC();
    const auto pBrush = GetWindow().CcSetBrushColor(
        GetTheme()->GetStyleColorD2D(pStyle, SfBack));
    const auto cx = rc.right - rc.left;
    const auto cy = rc.bottom - rc.top;
    if (pStyle->HasRoundCorner())
    {
        if (pStyle->rRound > std::min(cx, cy) / 2.f)
        {
            const D2D1_ELLIPSE Ell
            {
                { (rc.left + rc.right) / 2.f, (rc.top + rc.bottom) / 2.f },
                cx / 2.f, cy / 2.f
            };
            pDC->FillEllipse(Ell, pBrush);
        }
        else
        {
            const D2D1_ROUNDED_RECT Rrc{ rc, pStyle->rRound, pStyle->rRound };
            pDC->FillRoundedRectangle(Rrc, pBrush);
        }
    }
    else
        pDC->FillRectangle(rc, pBrush);

    if (pStyle->HasBorder())
    {
        const auto d = -pStyle->cxBorder / 2.f;
        pBrush->SetColor(GetTheme()->GetStyleColorD2D(pStyle, SfBorder));
        if (pStyle->HasRoundCorner())
        {
            if (pStyle->rRound > std::min(cx, cy) / 2.f)
            {
                const D2D1_ELLIPSE Ell
                {
                    { (rc.left + rc.right) / 2.f, (rc.top + rc.bottom) / 2.f },
                    cx / 2.f + d, cy / 2.f + d
                };
                pDC->DrawEllipse(Ell, pBrush, pStyle->cxBorder);
            }
            else
            {
                D2D1_ROUNDED_RECT Rrc{ rc, pStyle->rRound, pStyle->rRound };
                InflateRect(Rrc.rect, d, d);
                pDC->DrawRoundedRectangle(Rrc, pBrush, pStyle->cxBorder);
            }
        }
        else
        {
            D2D1_RECT_F rcFrame{ rc };
            InflateRect(rcFrame, d, d);
            pDC->DrawRectangle(rcFrame, pBrush, pStyle->cxBorder);
        }
    }
    return TmResult::Ok;
}

inline void CElement::DbgDrawFrame() const noexcept
{
#ifdef _DEBUG
    if (!(GetStyle() & DES_DBG_FRAME))
        return;
    const auto pBrush = GetWindow().CcSetBrushColor(D2D1::ColorF{ D2D1::ColorF::Red });
    constexpr float FrameWidth = 1.f;
    auto rc{ GetRectInClientD2D() };
    InflateRect(rc, -FrameWidth * 0.5f, -FrameWidth * 0.5f);
    GetDC()->DrawRectangle(rc, pBrush, FrameWidth);
#endif
}

EckInlineNdCe ID2D1DeviceContext* CElement::GetDC() const noexcept
{
    return GetWindow().RdGetDC();
}

EckInline     CElement* CElement::SetCapture()     noexcept { return GetWindow().EleSetCapture(this); }
EckInlineNdCe CElement* CElement::GetCapture()     noexcept { return GetWindow().EleGetCapture(); }
EckInline     void      CElement::ReleaseCapture() noexcept { GetWindow().EleReleaseCapture(); }
EckInline     void      CElement::SetFocus()       noexcept { GetWindow().EleSetFocus(this); }
EckInlineNdCe CElement* CElement::GetFocus()       noexcept { return GetWindow().EleGetFocus(); }
EckInline     bool      CElement::SetTimer(UINT_PTR uId, UINT uElapse) noexcept { return GetWindow().EleSetTimer(this, uId, uElapse); }
EckInline     bool      CElement::KillTimer(UINT_PTR uId) noexcept { return GetWindow().EleKillTimer(this, uId); }

class CUiaBase : public CElement::CUiaElement
{
public:
    STDMETHODIMP GetPropertyValue(PROPERTYID idProp, VARIANT* pRetVal) override
    {
        const auto pEle = (CElement*)m_pEle;
        switch (idProp)
        {
        case UIA_NamePropertyId:
            pRetVal->vt = VT_BSTR;
            pRetVal->bstrVal = pEle->GetText().ToBSTR();
            return S_OK;
        }
        return __super::GetPropertyValue(idProp, pRetVal);
    }
    STDMETHODIMP get_BoundingRectangle(UiaRect* pRetVal) override
    {
        if (!m_pEle)
        {
            *pRetVal = {};
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        auto rc{ GetElement()->GetWholeRectInClient() };
        GetElement()->LogicalToPixel(rc);
        RECT rcInScr{ (int)rc.left, (int)rc.top, (int)rc.right, (int)rc.bottom };
        ClientToScreen(GetElement()->GetWindow().Handle, &rcInScr);
        pRetVal->left = (double)rcInScr.left;
        pRetVal->top = (double)rcInScr.top;
        pRetVal->width = double(rcInScr.right - rcInScr.left);
        pRetVal->height = double(rcInScr.bottom - rcInScr.top);
        return S_OK;
    }

    EckInlineNdCe CElement* GetElement() const noexcept { return (CElement*)m_pEle; }
};
inline HRESULT CElement::EhUiaMakeInterface() noexcept
{
    const auto p = new CUiaBase{};
    UiaSetInterface(p);
    p->Release();
    return S_OK;
}
ECK_DUI_NAMESPACE_END
ECK_NAMESPACE_END