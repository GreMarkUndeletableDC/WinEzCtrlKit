#pragma once
#include "CWindow.h"
#include "GraphicsHelper.h"

ECK_NAMESPACE_BEGIN
struct NMPKBOWNERDRAW
{
    NMHDR nmhdr;
    PAINTSTRUCT* pps;
    RECT rcSrc;
};

class CPictureBox : public CWindow
{
public:
    ECK_RTTI(CPictureBox, CWindow);
    ECK_W_NONATTACHABLE(CPictureBox);
    ECK_W_CREATE_CLASS_INST(WCN_PICTUREBOX, g_hInstance);
private:
    HBITMAP m_hBitmap{};
    GpImage* m_pGpImage{};
    int m_cxImage{},
        m_cyImage{};

    int m_cxClient{},
        m_cyClient{};

    //int m_iScale{ 100 };
    //POINT m_ptViewOrg{};// 当前显示区域的左上角对应原图的位置

    COLORREF m_crBack{ CLR_DEFAULT };

    ImageMode m_eViewMode{ ImageMode::TopLeft };

    BITBOOL m_bScalable : 1 = false;
    BITBOOL m_b32BppHBitmap : 1 = false;
    BITBOOL m_bOwnerDraw : 1 = false;
    BITBOOL m_bAutoScaleToFit : 1 = true;
    BITBOOL m_bLBtnDown : 1 = true;
    BITBOOL m_bCurrFit : 1 = false;
public:
    LRESULT OnMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) noexcept override
    {
        switch (uMsg)
        {
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            BeginPaint(Handle, &ps);
            SetDCBrushColor(ps.hdc, m_crBack == CLR_DEFAULT ? TcCurrent()->crBack : m_crBack);
            FillRect(ps.hdc, &ps.rcPaint, GetStockBrush(DC_BRUSH));

            if (m_bScalable)// TODO:缩放
            {
                if (m_bOwnerDraw)
                {
                    // TODO:所有者绘制
                }
                else
                {

                }
            }
            else
            {
                if (m_bOwnerDraw)
                {

                }
                else if (m_pGpImage)
                {
                    GpGraphics* pGraphics;
                    GdipCreateFromHDC(ps.hdc, &pGraphics);
                    const GpRectF rcClient{ 0.f, 0.f, (float)m_cxClient, (float)m_cyClient };
                    const GpRectF rcSrc{ 0.f, 0.f, (float)m_cxImage, (float)m_cyImage };
                    DrawBackgroundImage(pGraphics, m_pGpImage, m_eViewMode,
                        rcClient, &rcSrc);
                    GdipDeleteGraphics(pGraphics);
                }
                else if (m_hBitmap)
                {
                    const auto hCDC = CreateCompatibleDC(ps.hdc);
                    SelectObject(hCDC, m_hBitmap);
                    const RECT rcClient{ 0, 0, m_cxClient, m_cyClient };
                    const RECT rcSrc{ 0, 0, m_cxImage, m_cyImage };
                    DrawBackgroundImage(ps.hdc, hCDC, m_eViewMode,
                        rcClient, &rcSrc, m_b32BppHBitmap);
                    DeleteDC(hCDC);
                }
            }
            EndPaint(Handle, &ps);
        }
        return 0;
        case WM_SIZE:
            ECK_GET_SIZE_LPARAM(m_cxClient, m_cyClient, lParam);
            return 0;
        }
        return CWindow::OnMessage(uMsg, wParam, lParam);
    }

    bool SetImage(HBITMAP hbm) noexcept
    {
        BITMAP bmp;
        if (!GetObjectW(hbm, sizeof(bmp), &bmp))
            return false;
        m_hBitmap = hbm;
        m_cxImage = bmp.bmWidth;
        m_cyImage = bmp.bmHeight;
        m_b32BppHBitmap = (bmp.bmBitsPixel == 32);
        return true;
    }

    GpStatus SetImage(GpImage* p) noexcept
    {
        UINT cx, cy;
        GpStatus gps;
        if ((gps = GdipGetImageWidth(p, &cx)) != Gdiplus::Ok)
            return gps;
        if ((gps = GdipGetImageHeight(p, &cy)) != Gdiplus::Ok)
            return gps;
        m_pGpImage = p;
        m_cxImage = (int)cx;
        m_cyImage = (int)cy;
        return Gdiplus::Ok;
    }

    EckInlineCe void SetViewMode(ImageMode i) noexcept { m_eViewMode = i; }
    EckInlineNdCe ImageMode GetViewMode() const noexcept { return m_eViewMode; }

    EckInlineCe void SetBackgroundColor(COLORREF cr) noexcept { m_crBack = cr; }
    EckInlineNdCe COLORREF GetBackgroundColor() const noexcept { return m_crBack; }
};
ECK_NAMESPACE_END