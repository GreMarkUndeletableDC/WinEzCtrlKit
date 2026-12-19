#pragma once
#include "CWindow.h"
#include "GraphicsHelper.h"
#include "CMenu.h"

ECK_NAMESPACE_BEGIN
class CForm : public CWindow
{
public:
    ECK_RTTI(CForm, CWindow);
    ECK_W_ATTACHABLE(CForm);
    ECK_W_CREATE_CLASS_INST(WCN_FORM, g_hInstance);
private:
    HBITMAP m_hbmBack{};
    int m_cxImage{},
        m_cyImage{};

    COLORREF m_crBack{ CLR_DEFAULT };

    int m_cxClient{},
        m_cyClient{};

    ImageMode m_eBkImageMode{ ImageMode::TopLeft };

    BITBOOL m_bMoveable : 1 = true;
    BITBOOL m_bFillWndImage : 1 = false;
    BITBOOL m_bEscClose : 1 = false;
    BITBOOL m_bMoveAnywhere : 1 = false;
    BITBOOL m_bColorDisableEdit : 1 = false;
public:

    bool PreTranslateMessage(const MSG& Msg) noexcept override
    {
        switch (Msg.message)
        {
        case WM_KEYDOWN:
        {
            if (m_bEscClose &&
                Msg.wParam == VK_ESCAPE &&
                IsWindowEnabled(GetHandle()))
            {
                PostMessageW(WM_CLOSE, 0, 0);
                return true;
            }
        }
        break;
        case WM_LBUTTONDOWN:
        {
            if (m_bMoveAnywhere && IsWindowEnabled(GetHandle()))
                if ((Msg.hwnd == GetHandle() ||
                    (::SendMessageW(Msg.hwnd, WM_GETDLGCODE, Msg.wParam, (LPARAM)&Msg) & DLGC_STATIC)))
                {
                    PostMessageW(WM_NCLBUTTONDOWN, HTCAPTION, 0);
                    return true;
                }
        }
        break;
        }
        return __super::PreTranslateMessage(Msg);
    }

    LRESULT OnMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) noexcept override
    {
        {
            bool bHandled;
            const auto lResult = TcColorControl(
                bHandled, uMsg, wParam, lParam, m_bColorDisableEdit, m_crBack);
            if (bHandled)
                return lResult;
        }

        switch (uMsg)
        {
        case WM_SIZE:
            ECK_GET_SIZE_LPARAM(m_cxClient, m_cyClient, lParam);
            return 0;

        case WM_PRINTCLIENT:
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            BeginPaint(Handle, wParam, ps);
            SetDCBrushColor(ps.hdc, m_crBack == CLR_DEFAULT ?
                TcCurrent()->crBack : m_crBack);
            FillRect(ps.hdc, &ps.rcPaint, GetStockBrush(DC_BRUSH));
            if (m_hbmBack)
            {
                const auto hCDC = CreateCompatibleDC(ps.hdc);
                SelectObject(hCDC, m_hbmBack);
                const RECT rcDst{ 0, 0, m_cxClient, m_cyClient };
                const RECT rcSrc{ 0, 0, m_cxImage, m_cyImage };
                DrawBackgroundImage(ps.hdc, hCDC, m_eBkImageMode, rcDst, &rcSrc);
                DeleteDC(hCDC);
            }
            EndPaint(Handle, wParam, ps);
        }
        return 0;

        case WM_ERASEBKGND:
        {
            const auto hDC = (HDC)wParam;
            RECT rc;
            GetClipBox(hDC, &rc);
            SetDCBrushColor(hDC, m_crBack == CLR_DEFAULT ?
                TcCurrent()->crBack : m_crBack);
            FillRect(hDC, &rc, GetStockBrush(DC_BRUSH));
        }
        return true;
        }

        return __super::OnMessage(uMsg, wParam, lParam);
    }

    EckInline void SetBackgroundImage(HBITMAP hbmBk) noexcept
    {
        m_hbmBack = hbmBk;
        BITMAP bm;
        GetObjectW(hbmBk, sizeof(bm), &bm);
        m_cxImage = bm.bmWidth;
        m_cyImage = bm.bmHeight;
    }
    EckInlineNdCe HBITMAP GetBackgroundImage() const noexcept { return m_hbmBack; }

    EckInlineCe void SetBackgroundMode(ImageMode iMode) noexcept { m_eBkImageMode = iMode; }
    EckInlineNdCe ImageMode GetBackgroundMode() const noexcept { return m_eBkImageMode; }

    EckInlineCe void SetBackgroundFillWindow(bool b) noexcept { m_bFillWndImage = b; }
    EckInlineNdCe bool GetBackgroundFillWindow() const noexcept { return m_bFillWndImage; }

    EckInline void SetMoveable(bool bMoveable) noexcept
    {
        m_bMoveable = bMoveable;
        CMenu SysMenu(GetSystemMenu(GetHandle(), false));
        if (bMoveable)
            SysMenu.EnableItem(SC_MOVE, MF_ENABLED, false);
        else
            SysMenu.EnableItem(SC_MOVE, MF_GRAYED, false);
        (void)SysMenu.Detach();
    }
    EckInlineNdCe bool GetMoveable() const noexcept { return m_bMoveable; }

    EckInlineCe void SetEscClose(bool b) noexcept { m_bEscClose = b; }
    EckInlineNdCe bool GetEscClose() const noexcept { return m_bEscClose; }

    EckInlineCe void SetDragMoveAnywhere(bool b) noexcept { m_bMoveAnywhere = b; }
    EckInlineNdCe bool GetDragMoveAnywhere() const noexcept { return m_bMoveAnywhere; }

    EckInlineCe void SetBackgroundColor(COLORREF crBk) noexcept { m_crBack = crBk; }
    EckInlineNdCe COLORREF GetBackgroundColor() const noexcept { return m_crBack; }

    EckInlineNdCe SIZE GetBackgroundImageSize() const noexcept { return { m_cxImage, m_cyImage }; }
};
ECK_NAMESPACE_END