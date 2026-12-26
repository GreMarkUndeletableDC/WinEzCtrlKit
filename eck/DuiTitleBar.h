#pragma once
#include "DuiBase.h"
#include "GraphicsHelper.h"
#include "CUxDwmWindowTheme.h"
#include "RefPtr.h"
#include "CMenu.h"

ECK_NAMESPACE_BEGIN
ECK_DUI_NAMESPACE_BEGIN
class CTitleBar : public CElement
{
private:
    enum : BYTE
    {
        IndexClose,
        IndexMaximize,
        IndexMinimize,
        IndexHelp,

        ButtonCount,
        IndexInvalid = ButtonCount,
    };

    RefPtr<CUxDwmWindowTheme> m_pUdwTheme{};
    ComPtr<ID2D1Bitmap1> m_pAtlas{};

    float m_cxButton[ButtonCount]{};
    float m_cyButton{};
    float m_cyButtonTop{};

    BYTE m_eInterMode{ (BYTE)D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR };
    BYTE m_eInterModeIcon{ (BYTE)D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR };

    BYTE m_idxHotPart{ IndexInvalid };
    BYTE m_idxPressedPart{ IndexInvalid };

    BYTE m_Button{};

    BITBOOL m_bSyncToStyle : 1{ true };
    BITBOOL m_bMaximized : 1{};
    BITBOOL m_bActive : 1{};


    EckInlineNdCe static BYTE PartToButtonIndex(UdwPart ePart) noexcept
    {
        switch (ePart)
        {
        case UdwPart::Close:    return IndexClose;
        case UdwPart::Maximize:
        case UdwPart::Restore:  return IndexMaximize;
        case UdwPart::Minimize: return IndexMinimize;
        case UdwPart::Help:     return IndexHelp;
        }
        return IndexInvalid;
    }
    EckInlineNdCe static UdwPart ButtonIndexToPart(BYTE idx, bool bMax = true) noexcept
    {
        switch (idx)
        {
        case IndexClose:    return UdwPart::Close;
        case IndexMaximize: return bMax ? UdwPart::Maximize : UdwPart::Restore;
        case IndexMinimize: return UdwPart::Minimize;
        case IndexHelp:     return UdwPart::Help;
        }
        return UdwPart::Invalid;
    }

    EckInlineNdCe static bool BuIsValidIndex(BYTE idx) noexcept
    {
        return idx < ButtonCount;
    }

    EckInlineNdCe bool BuGetVisible(BYTE idx) const noexcept
    {
        return !!(m_Button & (1 << idx));
    }
    EckInlineNdCe void BuSetVisible(BYTE idx, bool b) noexcept
    {
        if (b)
            m_Button |= (1 << idx);
        else
            m_Button &= ~(1 << idx);
    }

    EckInlineNdCe bool BuGetEnable(BYTE idx) const noexcept
    {
        return !!(m_Button & (1 << (idx + ButtonCount)));
    }
    EckInlineNdCe void BuSetEnable(BYTE idx, bool b) noexcept
    {
        if (b)
            m_Button |= (1 << (idx + ButtonCount));
        else
            m_Button &= ~(1 << (idx + ButtonCount));
    }

    float BuRightEdge() const noexcept
    {
        return GetWidth();
    }

    void BuGetRect(BYTE idx, _Out_ D2D1_RECT_F& rc) const noexcept
    {
        rc.top = m_cyButtonTop;
        rc.bottom = m_cyButtonTop + m_cyButton;
        float x = BuRightEdge();

        EckCounter(ButtonCount, i)
        {
            if (BuGetVisible(i))
            {
                if (idx == i)
                {
                    rc.left = x - m_cxButton[i];
                    rc.right = x;
                    return;
                }
                x -= m_cxButton[i];
            }
        }

        rc.left = 0;
        rc.right = x;
        rc.top = 0;
        rc.bottom = m_cyButtonTop + m_cyButton;
    }

    BYTE BuHitTest(Kw::Vector2 pt) const noexcept
    {
        D2D1_RECT_F rc;
        rc.top = m_cyButtonTop;
        rc.bottom = m_cyButtonTop + m_cyButton;
        float x = BuRightEdge();

        EckCounter(ButtonCount, i)
        {
            if (BuGetVisible(i))
            {
                rc.left = x - m_cxButton[i];
                rc.right = x;
                if (PointInRect(rc, pt))
                    return i;
                x -= m_cxButton[i];
            }
        }
        return IndexInvalid;
    }

    UdwState BuGetState(BYTE idx) const noexcept
    {
        if (!BuGetVisible(idx))
            return UdwState::Normal;
        if (!BuGetEnable(idx))
            return UdwState::Disabled;
        if (m_idxPressedPart == idx)
            return UdwState::Pressed;
        if (m_idxHotPart == idx)
            return UdwState::Hot;
        return UdwState::Normal;
    }

    void BuInvalidate(BYTE idx) noexcept
    {
        D2D1_RECT_F rc;
        if (!BuIsValidIndex(idx))
        {
            rc.top = m_cyButtonTop;
            rc.bottom = m_cyButtonTop + m_cyButton;
            rc.left = rc.right = BuRightEdge();
            EckCounter(ButtonCount, i)
            {
                if (BuGetVisible(i))
                    rc.left -= m_cxButton[i];
            }
            Invalidate(rc);
            return;
        }
        BuGetRect(idx, rc);
        Invalidate(rc);
    }

    void UpdateMetricsAndRedraw() noexcept
    {
        GetWindow().RdLockUpdate();
        BuInvalidate(IndexInvalid);
        UpdateMetrics();
        BuInvalidate(IndexInvalid);
        GetWindow().RdUnlockUpdate();
    }

    LRESULT OnWindowMessage(CWindow*, UINT uMsg, WPARAM wParam, LPARAM lParam, Slot&) noexcept
    {
        switch (uMsg)
        {
        case WM_SIZE:
        {
            const auto bMax = (wParam == SIZE_MAXIMIZED);
            if (m_bMaximized != bMax)
            {
                m_bMaximized = bMax;
                UpdateMetricsAndRedraw();
            }
        }
        break;
        case WM_NCACTIVATE:
        {
            const auto bActive = !!wParam;
            if (m_bActive != bActive)
            {
                m_bActive = bActive;
                BuInvalidate(IndexInvalid);
            }
        }
        break;
        case WM_STYLECHANGED:
        {
            if (!m_bSyncToStyle)
                break;
            const auto* const pss = (STYLESTRUCT*)lParam;
            bool bUpdate{};
            if ((int)wParam == GWL_EXSTYLE)
            {
                if ((pss->styleOld ^ pss->styleNew) &
                    (WS_EX_TOOLWINDOW | WS_EX_CONTEXTHELP))
                    bUpdate = true;
            }
            else
            {
                if ((pss->styleOld ^ pss->styleNew) &
                    (WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU))
                    bUpdate = true;
            }

            if (bUpdate)
            {
                SynchronizeToStyle();
                UpdateMetricsAndRedraw();
            }
        }
        break;
        }
        return 0;
    }

    EckInlineNdCe static bool IsMenuItemEnabled(UINT u) noexcept
    {
        if (u == UINT_MAX)
            return true;
        return !(u & (MF_GRAYED | MF_DISABLED));
    }

    bool PaintButton(BYTE idx, const D2D1_RECT_F& rcClip) noexcept
    {
        D2D1_RECT_F rcDst;
        BuGetRect(idx, rcDst);
        ElementToClient(rcDst);
        if (!IsRectsIntersect(rcDst, rcClip))
            return false;

        LogicalToPixel(rcDst);
        rcDst.left = RoundF<int>(rcDst.left);
        rcDst.right = RoundF<int>(rcDst.right);
        rcDst.top = RoundF<int>(rcDst.top);
        rcDst.bottom = RoundF<int>(rcDst.bottom);

        RECT rc, rcBack;
        UDW_EXTRA Extra;

        const auto ePart = ButtonIndexToPart(idx, !m_bMaximized);
        const auto eState = BuGetState(idx);
        bool bCloseAlone{};
        if (idx == IndexClose)
        {
            bCloseAlone = (
                !BuGetVisible(IndexMaximize) &&
                !BuGetVisible(IndexMinimize));
        }

        if (m_pUdwTheme->GetPartRect(
            rc, rcBack,
            ePart, eState,
            TmIsDarkMode(),
            m_bActive,
            bCloseAlone,
            GetWindow().GetUserDpi(),
            &Extra))
        {
            const auto& Back = m_pUdwTheme->AtPart(Extra.idxBack);
            DrawImageFromGrid(
                GetDC(), m_pAtlas.Get(),
                rcDst,
                MakeD2DRectF(rcBack),
                MarginsToD2DRectF(Back.mgContent),
                GetInterpolationMode());

            auto rcIcon = MakeD2DRectF(rc);
            CenterRect(rcIcon, rcDst);
            rcIcon.left = FloorF<int>(rcIcon.left + 0.5f);
            rcIcon.right = FloorF<int>(rcIcon.right + 0.5f);
            rcIcon.top = FloorF<int>(rcIcon.top + 0.5f);
            rcIcon.bottom = FloorF<int>(rcIcon.bottom + 0.5f);

            GetDC()->DrawBitmap(m_pAtlas.Get(), rcIcon, 1.f,
                GetIconInterpolationMode(), MakeD2DRectF(rc));
            return true;
        }
        return false;
    }
public:
    static RcPtr<CTheme> TmMakeDefaultTheme(bool bDark) noexcept;
    static RcPtr<CTheme> TmDefaultTheme(bool bDark) noexcept
    {
        static auto p1{ TmMakeDefaultTheme(true) };
        static auto p2{ TmMakeDefaultTheme(false) };
        return bDark ? p1 : p2;
    }

    HRESULT EhUiaMakeInterface() noexcept override;

    LRESULT OnEvent(UINT uMsg, WPARAM wParam, LPARAM lParam) noexcept override
    {
        switch (uMsg)
        {
        case WM_PAINT:
        {
            PAINTINFO ps;
            BeginPaint(ps, wParam, lParam);

            if (m_pUdwTheme && m_pAtlas)
            {
                float xDpi, yDpi;
                GetDC()->GetDpi(&xDpi, &yDpi);
                D2D1_MATRIX_3X2_F MatOld{};
                GetDC()->GetTransform(&MatOld);

                GetDC()->SetDpi(96, 96);
                D2D1_MATRIX_3X2_F Mat{ MatOld };
                Mat.dx = MatOld.dx * xDpi / 96.f;
                Mat.dy = MatOld.dy * yDpi / 96.f;
                GetDC()->SetTransform(Mat);

                GetDC()->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
                EckCounter(ButtonCount, i)
                {
                    if (BuGetVisible(i))
                        PaintButton(i, ps.rcClip);
                }
                GetDC()->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

                GetDC()->SetDpi(xDpi, yDpi);
                GetDC()->SetTransform(&MatOld);
            }

            DbgDrawFrame();
            EndPaint(ps);
        }
        return 0;

        case WM_NCHITTEST:
        {
            auto pt{ LpPoint(lParam) };
            ClientToElement(pt);
            const auto idx = BuHitTest(pt);
            switch (idx)
            {
            case IndexClose:    return HTCLOSE;
            case IndexMaximize: return HTMAXBUTTON;
            case IndexMinimize: return HTMINBUTTON;
            case IndexHelp:     return HTHELP;
            case IndexInvalid:
            {
                if (pt.y < m_cyButtonTop || pt.y>m_cyButtonTop + m_cyButton)
                    break;
                const auto y = DpiScale(
                    pt.y,
                    GetWindow().GetUserDpi(),
                    GetWindow().GetWindowDpi());
                if (!m_bMaximized &&
                    y < DaGetSystemMetrics(SM_CYFRAME, GetWindow().GetWindowDpi()))
                    return HTTOP;
                return HTCAPTION;
            }
            break;
            }
        }
        return HTTRANSPARENT;

        case WM_NCLBUTTONDOWN:
        {
            POINT ptInScr ECK_GET_PT_LPARAM(lParam);
            ScreenToClient(GetWindow().Handle, &ptInScr);
            Kw::Vector2 pt{ (float)ptInScr.x, (float)ptInScr.y };
            PixelToLogical(pt);
            ClientToElement(pt);

            auto idx = BuHitTest(pt);
            if (idx != m_idxPressedPart)
            {
                std::swap(idx, m_idxPressedPart);
                GetWindow().RdLockUpdate();
                BuInvalidate(idx);
                BuInvalidate(m_idxPressedPart);
                GetWindow().RdUnlockUpdate();
            }
        }
        return 0;

        case WM_NCLBUTTONUP:
        {
            if (IsValid() && BuIsValidIndex(m_idxPressedPart))
            {
                POINT ptInScr ECK_GET_PT_LPARAM(lParam);
                ScreenToClient(GetWindow().Handle, &ptInScr);
                Kw::Vector2 pt{ (float)ptInScr.x, (float)ptInScr.y };
                PixelToLogical(pt);
                ClientToElement(pt);

                const auto idx = BuHitTest(pt);
                if (m_idxPressedPart == idx)
                    switch (idx)
                    {
                    case IndexClose:
                        GetWindow().PostMessageW(WM_SYSCOMMAND, SC_CLOSE, 0);
                        break;
                    case IndexMaximize:
                        if (m_bMaximized)
                            GetWindow().PostMessageW(WM_SYSCOMMAND, SC_RESTORE, 0);
                        else
                            GetWindow().PostMessageW(WM_SYSCOMMAND, SC_MAXIMIZE, 0);
                        break;
                    case IndexMinimize:
                        GetWindow().PostMessageW(WM_SYSCOMMAND, SC_MINIMIZE, 0);
                        break;
                    case IndexHelp:
                        GetWindow().PostMessageW(WM_SYSCOMMAND, SC_CONTEXTHELP, 0);
                        break;
                    }
                const auto idxOld = m_idxPressedPart;
                m_idxPressedPart = IndexInvalid;
                if (BuIsValidIndex(idxOld))
                    BuInvalidate(idxOld);
            }
            else
                m_idxPressedPart = IndexInvalid;
        }
        return 0;

        case WM_NCMOUSEMOVE:
        {
            POINT ptInScr ECK_GET_PT_LPARAM(lParam);
            ScreenToClient(GetWindow().Handle, &ptInScr);
            Kw::Vector2 pt{ (float)ptInScr.x, (float)ptInScr.y };
            PixelToLogical(pt);
            ClientToElement(pt);

            auto idx = BuHitTest(pt);
            if (idx != m_idxHotPart)
            {
                std::swap(idx, m_idxHotPart);
                GetWindow().RdLockUpdate();
                BuInvalidate(idx);
                BuInvalidate(m_idxHotPart);
                GetWindow().RdUnlockUpdate();
            }
        }
        return 0;

        case WM_MOUSELEAVE:
        {
            if (BuIsValidIndex(m_idxHotPart))
            {
                const auto idxOld = m_idxHotPart;
                m_idxHotPart = IndexInvalid;
                BuInvalidate(idxOld);
            }
        }
        return 0;

        case WM_CAPTURECHANGED:
        {
            if (BuIsValidIndex(m_idxPressedPart))
            {
                const auto idxOld = m_idxPressedPart;
                m_idxPressedPart = IndexInvalid;
                BuInvalidate(idxOld);
            }
        }
        return 0;

        case WM_DPICHANGED:
            UpdateMetrics();
            Invalidate();
            break;

        case WM_STYLECHANGED:
            TmAutoSwitchTheme(this, wParam);
            break;

        case WM_CREATE:
        {
            GetWindow().GetEventChain().Connect(this, &CTitleBar::OnWindowMessage, MHI_DUI_TITLEBAR);
            m_bMaximized = IsZoomed(GetWindow().Handle);
            m_bActive = (
                GetForegroundWindow() == GetWindow().Handle ||
                GetActiveWindow() == GetWindow().Handle);
            SynchronizeToStyle();
            SynchronizeToSystemMenu();
            UpdateMetrics();
        }
        break;

        case WM_DESTROY:
            GetWindow().GetEventChain().Disconnect(MHI_DUI_TITLEBAR);
            m_pAtlas.Clear();
            break;
        }
        return __super::OnEvent(uMsg, wParam, lParam);
    }

    void UpdateMetrics() noexcept
    {
        const auto iDpi = GetWindow().GetUserDpi();
        if (g_NtVersion.uMajor >= 10)
        {
            const auto dwExStyle = GetWindow().GetExStyle();
            const auto bToolWindow = (dwExStyle & WS_EX_TOOLWINDOW) != 0;

            const int cyBase = DaGetSystemMetrics(
                bToolWindow ? SM_CYSMSIZE : SM_CYSIZE, iDpi);
            const int cxBase = Floor<int>(cyBase * (21.f / 22.f) + 0.5f);

            float cxClose, cxMax, cxMin, cxHelp, cyButton;
            float cyButtonTop{};
            if (bToolWindow)
            {
                cxClose = cxMax = cxMin = cxHelp = cyButton = (float)cxBase;
                if (!m_bMaximized)
                {
                    const auto d =
                        DaGetSystemMetrics(SM_CYSMCAPTION, iDpi) +
                        DaGetSystemMetrics(SM_CYFRAME, iDpi) +
                        DaGetSystemMetrics(SM_CXPADDEDBORDER, iDpi);
                    cyButtonTop = (float)std::max(0, d - cyBase - 2);
                }
            }
            else if (m_bMaximized)
            {
                cxClose = FloorF<int>(cxBase * (49.f / 22.f) + 0.5f) + 1.f;
                cxMax = FloorF<int>(cxBase * (48.f / 22.f) + 0.5f);
                cxMin = FloorF<int>(
                    cxBase * ((BuGetVisible(IndexHelp) ? 48.f : 49.f) / 22.f) + 0.5f);
                cxHelp = FloorF<int>(cxBase * (49.f / 22.f) + 0.5f);
                cyButton = (float)cyBase;
            }
            else
            {
                const auto bHasOther =
                    BuGetVisible(IndexMaximize) ||
                    BuGetVisible(IndexMinimize) ||
                    BuGetVisible(IndexHelp);
                cxClose = FloorF<int>(
                    cxBase * ((bHasOther ? 49.f : 36.f) / 22.f) + 0.5f);
                cxMax = FloorF<int>(cxBase * (48.f / 22.f) + 0.5f);
                cxMin = FloorF<int>(
                    cxBase * ((BuGetVisible(IndexHelp) ? 48.f : 49.f) / 22.f) + 0.5f);
                cxHelp = FloorF<int>(cxBase * (49.f / 22.f) + 0.5f);
                cyButton = float(
                    cyBase +
                    DaGetSystemMetrics(SM_CYFRAME, iDpi) +
                    DaGetSystemMetrics(SM_CXPADDEDBORDER, iDpi));
                cyButtonTop = 1.f;
            }

            m_cxButton[IndexClose] = PixelToLogical(cxClose);
            m_cxButton[IndexMaximize] = PixelToLogical(cxMax);
            m_cxButton[IndexMinimize] = PixelToLogical(cxMin);
            m_cxButton[IndexHelp] = PixelToLogical(cxHelp);
            m_cyButton = PixelToLogical(cyButton);
            m_cyButtonTop = PixelToLogical(cyButtonTop);
            return;
        }

        if (g_NtVersion.uMajor == 6 && (g_NtVersion.uMinor == 2 || g_NtVersion.uMinor == 3))
        {
            m_cxButton[IndexClose] = 46;
            m_cxButton[IndexMaximize] = m_cxButton[IndexMinimize] =
                m_cxButton[IndexClose] * 80 / 150;
            m_cyButton = 21;
            m_cyButtonTop = 0.f;
        }
        else
        {
            m_cxButton[IndexMaximize] = m_cxButton[IndexMinimize] =
                m_cxButton[IndexClose] = 46;
            m_cyButton = 31;
            m_cyButtonTop = 0.f;
        }
    }

    // 函数永不返回UdwPart::Restore，使用UdwPart::Maximize代替
    UdwPart HitTest(Kw::Vector2 ptInEle) const noexcept
    {
        if (ptInEle.x < 0 || ptInEle.x > BuRightEdge() ||
            ptInEle.y < 0 || ptInEle.y > std::min(GetHeight(), m_cyButtonTop + m_cyButton))
            return UdwPart::Invalid;
        return ButtonIndexToPart(BuHitTest(ptInEle));
    }

    void GetPartRect(UdwPart ePart, _Out_ Kw::Rect& rc) const noexcept
    {
        const auto idx = PartToButtonIndex(ePart);
        BuGetRect(idx, *(D2D1_RECT_F*)&rc);
    }

    void InvalidatePart(UdwPart ePart, bool bUpdateNow = true) noexcept
    {
        const auto idx = PartToButtonIndex(ePart);
        BuInvalidate(idx);
    }

    void SynchronizeToSystemMenu() noexcept
    {
        CMenu Menu{ GetSystemMenu(GetWindow().Handle, false) };
        BuSetEnable(
            IndexClose,
            IsMenuItemEnabled(Menu.GetItemState(SC_CLOSE, false)));
        BuSetEnable(
            IndexMaximize,
            IsMenuItemEnabled(Menu.GetItemState(SC_MAXIMIZE, false)) &&
            IsMenuItemEnabled(Menu.GetItemState(SC_RESTORE, false)));
        BuSetEnable(
            IndexMinimize,
            IsMenuItemEnabled(Menu.GetItemState(SC_MINIMIZE, false)));
        BuSetEnable(
            IndexHelp,
            IsMenuItemEnabled(Menu.GetItemState(SC_CONTEXTHELP, false)));
        (void)Menu.Detach();
    }
    void SynchronizeToStyle() noexcept
    {
        const auto dwStyle = GetWindow().GetStyle();
        const auto dwExStyle = GetWindow().GetExStyle();
        BuSetVisible(IndexClose, !!(dwStyle & WS_SYSMENU));
        BuSetVisible(IndexMaximize, !!(dwStyle & WS_MAXIMIZEBOX));
        BuSetVisible(IndexMinimize, !!(dwStyle & WS_MINIMIZEBOX));
        BuSetVisible(IndexHelp,
            (dwExStyle & WS_EX_CONTEXTHELP) &&
            !(dwStyle & WS_MAXIMIZEBOX));
    }

    EckInlineCe void SetInterpolationMode(D2D1_INTERPOLATION_MODE e) noexcept { m_eInterMode = (BYTE)e; }
    EckInlineNdCe D2D1_INTERPOLATION_MODE GetInterpolationMode() const noexcept { return (D2D1_INTERPOLATION_MODE)m_eInterMode; }
    EckInlineCe void SetIconInterpolationMode(D2D1_INTERPOLATION_MODE e) noexcept { m_eInterModeIcon = (BYTE)e; }
    EckInlineNdCe D2D1_INTERPOLATION_MODE GetIconInterpolationMode() const noexcept { return (D2D1_INTERPOLATION_MODE)m_eInterModeIcon; }

    EckInlineCe void SetSynchronizeToStyle(bool b) noexcept { m_bSyncToStyle = b; }
    EckInlineNdCe bool GetSynchronizeToStyle() const noexcept { return m_bSyncToStyle; }

    EckInline void SetUxDwmWindowTheme(RefPtr<CUxDwmWindowTheme> p) noexcept { m_pUdwTheme = std::move(p); }
    EckInlineNdCe auto& GetUxDwmWindowTheme() const noexcept { return m_pUdwTheme; }
    EckInline void SetThemeAtlas(ComPtr<ID2D1Bitmap1> p) noexcept { m_pAtlas = std::move(p); }
    EckInlineNdCe auto& GetThemeAtlas() const noexcept { return m_pAtlas; }

    EckInlineNdCe bool ButtonGetVisible(UdwPart ePart) const noexcept
    {
        const auto idx = PartToButtonIndex(ePart);
        if (idx == IndexInvalid)
            return false;
        return BuGetVisible(idx);
    }
    EckInlineNdCe void ButtonSetVisible(UdwPart ePart, bool b) noexcept
    {
        const auto idx = PartToButtonIndex(ePart);
        if (idx == IndexInvalid)
            return;
        BuSetVisible(idx, b);
    }

    EckInlineNdCe bool ButtonGetEnable(UdwPart ePart) const noexcept
    {
        const auto idx = PartToButtonIndex(ePart);
        if (idx == IndexInvalid)
            return false;
        return BuGetEnable(idx);
    }
    EckInlineNdCe void ButtonSetEnable(UdwPart ePart, bool b) noexcept
    {
        const auto idx = PartToButtonIndex(ePart);
        if (idx == IndexInvalid)
            return;
        BuSetEnable(idx, b);
    }
};


class CTmTitleBar : public CTheme
{
public:
    TmResult Draw(
        CElement* pEle,
        const SimpleStyle* pStyle,
        UINT idPart,
        const D2D1_RECT_F& rc,
        _In_opt_ const D2D1_RECT_F* prcClip) noexcept override
    {
        return TmResult::NotSupport;
    }
};
inline RcPtr<CTheme> CTitleBar::TmMakeDefaultTheme(bool bDark) noexcept
{
    return TmMakeTheme<CTmTitleBar>(bDark);
}


class CUiaTitleBar : public CUiaBase
{
    STDMETHODIMP GetPropertyValue(PROPERTYID idProp, VARIANT* pRetVal) override
    {
        if (idProp == UIA_ControlTypePropertyId)
        {
            pRetVal->vt = VT_I4;
            pRetVal->intVal = UIA_TitleBarControlTypeId;
            return S_OK;
        }
        return CUiaBase::GetPropertyValue(idProp, pRetVal);
    }
};
inline HRESULT CTitleBar::EhUiaMakeInterface() noexcept
{
    const auto p = new CUiaTitleBar{};
    UiaSetInterface(p);
    p->Release();
    return S_OK;
}
ECK_DUI_NAMESPACE_END
ECK_NAMESPACE_END