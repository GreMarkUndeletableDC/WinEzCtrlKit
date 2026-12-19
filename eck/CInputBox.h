#pragma once
#include "CDialog.h"
#include "CEditExt.h"
#include "CButton.h"
#include "ClipboardHelper.h"

ECK_NAMESPACE_BEGIN
enum :UINT
{
    // 相对屏幕居中
    IPBF_CENTERSCREEN = (1u << 0),
    // 相对父窗口居中
    IPBF_CENTERPARENT = (1u << 1),
    // 仅供内部使用
    IPBF_DLGFLAGSMASK = IPBF_CENTERSCREEN | IPBF_CENTERPARENT,
    // 多行输入
    IPBF_MULTILINE = (1u << 2),
    // 窗口大小可调
    IPBF_RESIZEABLE = (1u << 3),
    // 调用者给定宽度，由输入框计算高度
    IPBF_FIXWIDTH = (1u << 4),
};

struct INPUTBOXOPT
{
    PCWSTR pszTitle;
    PCWSTR pszInitContent;
    PCWSTR pszMainTip;
    PCWSTR pszTip;
    CStringW rsInput;
    UINT uFlags;
    int x;
    int y;
    int cx;
    int cy;
    CEditExt::InputMode eInputMode;
};

class CInputBox : public CDialogExt
{
public:
    ECK_RTTI(CInputBox, CDialogExt);
    ECK_W_NONATTACHABLE(CInputBox);
public:
    static constexpr int TextPadding = 6;
    static constexpr int Margin = 10;
    static constexpr int ButtonWidth = 80;
    static constexpr int ButtonHeight = 32;
    static constexpr int MultiLineEditHeight = 100;
private:
    INPUTBOXOPT* m_pOpt{};

    HFONT m_hFont{};

    CEditExt m_ED{};
    CButton m_BTOk{};
    CButton m_BTCancel{};

    HTHEME m_hTheme{};

    int m_cyMainTip{};
    int m_cyTip{};
    int m_cxClient{},
        m_cyClient{};
    int m_cySingleLineText{};

    int m_iDpi{ USER_DEFAULT_SCREEN_DPI };

    EckInlineNdCe int DpiSize(int i) const noexcept
    {
        return DpiScale(i, m_iDpi);
    }

    void UpdateTextMetrics() noexcept
    {
        HDC hCDC = CreateCompatibleDC(nullptr);
        SelectObject(hCDC, m_hFont);
        TEXTMETRICW tm;
        GetTextMetricsW(hCDC, &tm);
        m_cySingleLineText = tm.tmHeight + DpiSize(TextPadding) * 2;
        DeleteDC(hCDC);
    }

    void UpdateDpi(int iDpi) noexcept
    {
        m_iDpi = iDpi;
    }

    void UpdateDpiControlSize() noexcept
    {
        const auto dMargin = DpiSize(Margin);
        const auto dTextPadding = DpiSize(TextPadding);
        const auto cxButton = DpiSize(ButtonWidth);
        const auto cyButton = DpiSize(ButtonHeight);

        auto hDwp = BeginDeferWindowPos(3);

        int y = dMargin + dTextPadding * 2 + m_cyMainTip + m_cyTip;
        const int cyEdit =
            (m_pOpt->uFlags & IPBF_MULTILINE) ?
            (m_cyClient - y - dTextPadding - cyButton - dMargin) :
            m_cySingleLineText;
        hDwp = DeferWindowPos(hDwp, m_ED.Handle, nullptr,
            dMargin,
            y,
            m_cxClient - dMargin * 2,
            cyEdit,
            SWP_NOZORDER | SWP_NOACTIVATE);
        y = m_cyClient - dMargin - cyButton;
        hDwp = DeferWindowPos(hDwp, m_BTCancel.Handle, nullptr,
            m_cxClient - dMargin - cxButton,
            y,
            cxButton,
            cyButton,
            SWP_NOZORDER | SWP_NOACTIVATE);
        hDwp = DeferWindowPos(hDwp, m_BTOk.Handle, nullptr,
            m_cxClient - dMargin - cxButton * 2 - dTextPadding,
            y,
            cxButton,
            cyButton,
            SWP_NOZORDER | SWP_NOACTIVATE);

        EndDeferWindowPos(hDwp);
    }

    void UpdateThemeSize() noexcept
    {
        RECT rc;
        DTTOPTS Opt{ sizeof(DTTOPTS), DTT_CALCRECT };
        const auto dMargin = DpiSize(Margin);

        const auto hCDC = CreateCompatibleDC(nullptr);

        rc = { 0, 0, m_cxClient - dMargin * 2, m_cyClient };
        DrawThemeTextEx(
            m_hTheme,
            hCDC,
            TEXT_MAININSTRUCTION,
            0,
            m_pOpt->pszMainTip,
            -1,
            DT_NOPREFIX | DT_EDITCONTROL | DT_WORDBREAK | DT_CALCRECT,
            &rc,
            &Opt);
        m_cyMainTip = rc.bottom;

        rc = { 0, 0, m_cxClient - dMargin * 2, m_cyClient };
        DrawThemeTextEx(
            m_hTheme,
            hCDC,
            TEXT_BODYTEXT,
            0,
            m_pOpt->pszTip,
            -1,
            DT_NOPREFIX | DT_EDITCONTROL | DT_WORDBREAK | DT_CALCRECT,
            &rc,
            &Opt);
        m_cyTip = rc.bottom;
        DeleteDC(hCDC);
    }

    void OnCopy() noexcept
    {
        const bool bChs = (LANGIDFROMLCID(GetThreadLocale()) ==
            MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED));

        constexpr PCWSTR pszDiv = L"---------------------------\r\n";
        constexpr PCWSTR pszDiv2 = L"\r\n---------------------------\r\n";
        constexpr PCWSTR pszDiv3 = L"\r\n---------------------------";

        CStringW rs{};
        rs.PushBack(pszDiv);
        rs.PushBack(m_pOpt->pszTitle);
        rs.PushBack(pszDiv2);
        rs.PushBack(m_pOpt->pszMainTip);
        rs.PushBack(pszDiv2);
        rs.PushBack(m_pOpt->pszTip);
        rs.PushBack(pszDiv2);
        rs.PushBack(m_ED.GetText());
        rs.PushBack(pszDiv2);
        if (bChs)
            rs.PushBack(L"确认输入    取消");
        else
            rs.PushBack(L"OK    Cancel");
        rs.PushBack(pszDiv3);
        SetClipboardString(Handle, rs.Data(), rs.Size());
    }
public:
    bool PreTranslateMessage(const MSG& Msg) noexcept override
    {
        if (Msg.message == WM_KEYDOWN &&
            Msg.wParam == 'C' &&
            (GetAsyncKeyState(VK_CONTROL) & 0x8000))
        {
            if (GetFocus() == m_ED.Handle)
            {
                int iSelBegin, iSelEnd;
                m_ED.GetSelection(&iSelBegin, &iSelEnd);
                if (iSelBegin != iSelEnd)
                    goto NoCopy;
            }
            OnCopy();
            MessageBeep(MB_OK);
        NoCopy:;
        }
        return __super::PreTranslateMessage(Msg);
    }

    bool OnInitializeDialog(HWND hFocus, LPARAM lParam) noexcept override
    {
        UpdateDpi(GetDpi(Handle));
        m_hFont = DftCreate(m_iDpi);
        UpdateTextMetrics();

        SetExplorerTheme();
        m_hTheme = OpenThemeData(Handle, L"TextStyle");

        DWORD dwEDStyle = WS_TABSTOP | WS_GROUP | WS_VISIBLE |
            WS_CHILD | ES_WANTRETURN;
        if (m_pOpt->uFlags & IPBF_MULTILINE)
        {
            m_ED.SetMultiLine(true);
            dwEDStyle |= WS_VSCROLL;
        }
        m_ED.Create(m_pOpt->pszInitContent, dwEDStyle, WS_EX_CLIENTEDGE,
            0, 0, 0, 0, Handle, 0);
        if (m_pOpt->eInputMode != CEditExt::InputMode::ReadOnly)
            m_ED.SetInputMode(m_pOpt->eInputMode);

        const bool bChs = (LANGIDFROMLCID(GetThreadLocale()) ==
            MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED));
        m_BTOk.Create(bChs ? L"确认输入(&O)" : L"&OK",
            WS_TABSTOP | WS_GROUP | WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 0,
            0, 0, 0, 0, Handle, IDOK);
        m_BTCancel.Create(bChs ? L"取消(&C)" : L"&Cancel",
            WS_TABSTOP | WS_CHILD | WS_VISIBLE, 0,
            0, 0, 0, 0, Handle, IDCANCEL);

        RECT rcClient{};
        GetClientRect(Handle, &rcClient);
        m_cxClient = rcClient.right;
        m_cyClient = rcClient.bottom;

        UpdateThemeSize();
        if (m_pOpt->uFlags & IPBF_FIXWIDTH)
        {
            RECT rc{ 0, 0, rcClient.right, 0 };
            rc.bottom =
                m_cyMainTip + m_cyTip + DpiSize(TextPadding) * 3 +
                DpiSize(ButtonHeight) + DpiSize(Margin) * 2 +
                (IsBitSet(m_pOpt->uFlags, IPBF_MULTILINE) ?
                    DpiSize(MultiLineEditHeight) : m_cySingleLineText);

            DaAdjustWindowRectEx(&rc, GetStyle(), false, GetExStyle(), m_iDpi);

            POINT pt;
            if (IsBitSet(m_pOpt->uFlags, IPBF_CENTERPARENT))
                pt = CalculateCenterWindowPosition(
                    (HWND)lParam, rc.right - rc.left, rc.bottom - rc.top);
            else if (IsBitSet(m_pOpt->uFlags, IPBF_CENTERSCREEN))
                pt = CalculateCenterWindowPosition(
                    nullptr, rc.right - rc.left, rc.bottom - rc.top);
            else
                pt = { m_pOpt->x, m_pOpt->y };
            SetWindowPos(
                Handle, nullptr,
                pt.x, pt.y, rc.right - rc.left, rc.bottom - rc.top,
                SWP_NOZORDER | SWP_NOACTIVATE);
        }
        m_ED.SelectAll();

        UpdateDpiControlSize();
        ApplyWindowFont(Handle, m_hFont);
        Show(SW_SHOW);
        SetFocus(m_ED.Handle);
        return false;
    }

    LRESULT OnMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) noexcept override
    {
        switch (uMsg)
        {
        case WM_PRINTCLIENT:
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            BeginPaint(Handle, wParam, ps);
            const auto* const ptc = TcCurrent();
            SetDCBrushColor(ps.hdc, ptc->crBack);
            FillRect(ps.hdc, &ps.rcPaint, GetStockBrush(DC_BRUSH));

            const auto dMargin = DpiSize(Margin);
            RECT rc{ dMargin, dMargin, m_cxClient - dMargin, m_cyClient };
            DrawThemeTextEx(
                m_hTheme,
                ps.hdc,
                TEXT_MAININSTRUCTION,
                0,
                m_pOpt->pszMainTip,
                -1,
                DT_NOPREFIX | DT_EDITCONTROL | DT_WORDBREAK | DT_NOCLIP,
                &rc,
                nullptr);

            rc.top += (m_cyMainTip + DpiSize(TextPadding));
            DrawThemeTextEx(
                m_hTheme,
                ps.hdc,
                TEXT_BODYTEXT,
                0,
                m_pOpt->pszTip,
                -1,
                DT_NOPREFIX | DT_EDITCONTROL | DT_WORDBREAK | DT_NOCLIP,
                &rc,
                nullptr);
            EndPaint(Handle, wParam, ps);
        }
        return 0;

        case WM_SIZE:
        {
            ECK_GET_SIZE_LPARAM(m_cxClient, m_cyClient, lParam);
            UpdateThemeSize();
            UpdateDpiControlSize();
        }
        return 0;

        case WM_DPICHANGED:
        {
            const auto prc = (RECT*)lParam;
            SetWindowPos(Handle, nullptr,
                prc->left, prc->top, prc->right - prc->left, prc->bottom - prc->top,
                SWP_NOZORDER | SWP_NOACTIVATE);

            CloseThemeData(m_hTheme);
            m_hTheme = OpenThemeData(Handle, L"TextStyle");

            const int iOldDpi = m_iDpi;
            UpdateDpi(LOWORD(wParam));
            const auto hOldFont = m_hFont;
            m_hFont = ReCreateFontForDpiChanged(m_hFont, m_iDpi, iOldDpi);
            ApplyWindowFont(Handle, m_hFont);
            DeleteObject(hOldFont);

            UpdateTextMetrics();
            UpdateThemeSize();
            UpdateDpiControlSize();
        }
        return 0;

        case WM_THEMECHANGED:
            CloseThemeData(m_hTheme);
            m_hTheme = OpenThemeData(Handle, L"TextStyle");
            Redraw();
            break;

        case WM_COPY:
            OnCopy();
            return true;

        case WM_DESTROY:
        {
            CloseThemeData(m_hTheme);
            m_hTheme = nullptr;
            DeleteObject(m_hFont);
            m_hFont = nullptr;
        }
        break;
        }

        return __super::OnMessage(uMsg, wParam, lParam);
    }

    void OnOk(HWND hCtrl) noexcept override
    {
        m_pOpt->rsInput = m_ED.GetText();
        EndDialog(true);
    }

    void OnCancel(HWND hCtrl) noexcept override
    {
        m_pOpt->rsInput = CStringW{};
        EndDialog(false);
    }

    INT_PTR CreateModalDialog(HWND hParent, void* pData = nullptr) noexcept override
    {
        if (!pData)
        {
            EckDbgPrint(L"** WARNING ** CInputBox::CreateModalDialog: pData is nullptr.");
            EckDbgBreak();
            return false;
        }
        m_pOpt = (INPUTBOXOPT*)pData;
        const UINT uDlgFlags = (m_pOpt->uFlags & IPBF_FIXWIDTH) ?
            0 : (m_pOpt->uFlags & IPBF_DLGFLAGSMASK);

        InternalCreateModalDialog(0, WCN_DIALOG, m_pOpt->pszTitle,
            WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN |
            ((m_pOpt->uFlags & IPBF_RESIZEABLE) ? (WS_SIZEBOX | WS_MAXIMIZEBOX) : 0),
            m_pOpt->x,
            m_pOpt->y,
            m_pOpt->cx ? m_pOpt->cx : DpiScale(480, GetMonitorDpi(GetOwnerMonitor(hParent))),
            m_pOpt->cy,
            hParent, nullptr, g_hInstance, hParent, uDlgFlags);
        return m_iResult;
    }
};

inline bool InputBox(CStringW& rs, HWND hParent, PCWSTR pszMainTip, PCWSTR pszTip = nullptr,
    PCWSTR pszInitContent = nullptr, PCWSTR pszTitle = nullptr, bool bMultiLine = false,
    CEditExt::InputMode eInputMode = CEditExt::InputMode::Normal) noexcept
{
    INPUTBOXOPT Opt{};
    Opt.pszMainTip = pszMainTip;
    Opt.pszTip = pszTip;
    Opt.pszInitContent = pszInitContent;
    Opt.pszTitle = pszTitle;
    Opt.uFlags = IPBF_CENTERPARENT | IPBF_FIXWIDTH | (bMultiLine ? IPBF_MULTILINE : 0);
    Opt.eInputMode = eInputMode;
    CInputBox ib{};
    if (ib.CreateModalDialog(hParent, &Opt))
    {
        rs = std::move(Opt.rsInput);
        return true;
    }
    return false;
}
ECK_NAMESPACE_END