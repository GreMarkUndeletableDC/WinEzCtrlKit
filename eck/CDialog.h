#pragma once
#include "CWindow.h"

ECK_NAMESPACE_BEGIN
class CDialog : public CWindow
{
public:
    ECK_RTTI(CDialog, CWindow);
protected:
    INT_PTR m_iResult{};
    HWND m_hTop{};
    COLORREF m_crBack{ CLR_DEFAULT };

    BITBOOL m_bModal : 1{};
    BITBOOL m_bColorDisableEdit : 1{};

    EckInline HWND PreModal(HWND hParent) noexcept
    {
        m_bModal = true;
        return GetSafeOwner(hParent, &m_hTop);
    }

    EckInline void PostModal() noexcept
    {
        m_bModal = false;
        if (!m_hTop)
            return;
        EnableWindow(m_hTop, true);
        m_hTop = nullptr;
    }

    void MessageLoop() noexcept
    {
        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0))
        {
            if (!eck::PreTranslateMessage(msg))
            {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }

    EckInline INT_PTR InternalCreateModalDialog(
        HINSTANCE hInst,
        PCWSTR pszTemplate,
        HWND hParent,
        LPARAM lParam = 0,
        FWindowCreating pfnCreatingProc = nullptr) noexcept
    {
        m_bModal = true;

        const HWND hOwner = PreModal(hParent);
        bool bNeedEnableOwner;
        if (hOwner && hOwner != GetDesktopWindow() && IsWindowEnabled(hOwner))
        {
            bNeedEnableOwner = true;
            EnableWindow(hOwner, false);
        }
        else
            bNeedEnableOwner = false;

        TcPreCreateWindow(this, pfnCreatingProc);
        CreateDialogParamW(hInst, pszTemplate, hParent, EckDialogProcedure, lParam);
        if (TcPostCreateWindow())
        {
            if (bNeedEnableOwner)
                EnableWindow(hOwner, true);
            PostModal();
            return 0;
        }

        MessageLoop();
        if (bNeedEnableOwner)
            EnableWindow(hOwner, true);
        if (hParent)
            SetActiveWindow(hParent);
        PostModal();
        Destroy();
        return m_iResult;
    }

    EckInline HWND InternalCreateModelessDialog(
        HINSTANCE hInst,
        PCWSTR pszTemplate,
        HWND hParent,
        LPARAM lParam = 0,
        FWindowCreating pfnCreatingProc = nullptr) noexcept
    {
        m_bModal = false;
        TcPreCreateWindow(this, pfnCreatingProc);
        const auto r = CreateDialogParamW(hInst, pszTemplate, hParent, EckDialogProcedure, lParam);
        if (TcPostCreateWindow())
            return 0;
        return r;
    }
public:
    static INT_PTR CALLBACK EckDialogProcedure(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam) noexcept
    {
        const auto pDlg = DbgDynamicCast<CDialog*>(CWindowFromHandle(hDlg));
#ifdef _DEBUG
        if (!pDlg)
        {
            EckDbgPrintWithLocation(L"** WARNING **  CDialog指针为NULL");
            EckDbgBreak();
            return false;
        }
#endif // _DEBUG
        if (uMsg == WM_INITDIALOG)
            return pDlg->OnInitializeDialog((HWND)wParam, lParam);
        return false;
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
        case WM_NCCREATE:
            m_iResult = 0;
            SetWindowLongPtrW(Handle, DWLP_DLGPROC, (LONG_PTR)EckDialogProcedure);
            break;
        case WM_DESTROY:
            m_bModal = false;
            break;
        case WM_COMMAND:
        {
            if (HIWORD(wParam) == BN_CLICKED)
                switch (LOWORD(wParam))
                {
                case IDOK:
                    OnOk((HWND)lParam);
                    break;
                case IDCANCEL:
                    OnCancel((HWND)lParam);
                    break;
                }
        }
        break;
        }

        return __super::OnMessage(uMsg, wParam, lParam);
    }

    virtual bool OnInitializeDialog(HWND hFocus, LPARAM lParam) noexcept { return true; }

    virtual HWND CreateModelessDialog(HWND hParent, void* pData = nullptr) noexcept
    {
        EckBugCheck(BccNotImplemented, L"CDialog::CreateModelessDialog not implemented");
    }

    virtual INT_PTR CreateModalDialog(HWND hParent, void* pData = nullptr) noexcept
    {
        EckBugCheck(BccNotImplemented, L"CDialog::CreateModalDialog not implemented");
    }

    virtual bool EndDialog(INT_PTR nResult) noexcept
    {
        m_iResult = nResult;
        if (m_bModal)
        {
            PostQuitMessage(0);
            return true;
        }
        else
            return Destroy();
    }

    virtual void OnOk(HWND hCtrl) noexcept
    {
        EndDialog(0);
    }

    virtual void OnCancel(HWND hCtrl) noexcept
    {
        EndDialog(0);
    }

    EckInline void SetBackgroundColor(COLORREF cr) noexcept { m_crBack = cr; }
    EckInline void SetAllowColorDisableEdit(bool b) noexcept { m_bColorDisableEdit = b; }
};

enum : UINT
{
    DLGNCF_CENTERSCREEN = (1u << 0),
    DLGNCF_CENTERPARENT = (1u << 1),
};

class CDialogExt : public CDialog
{
public:
    ECK_RTTI(CDialogExt, CDialog);

    constexpr static LONG_PTR ExtraOffset = DLGWINDOWEXTRA;
protected:
    INT_PTR InternalCreateModalDialog(
        DWORD dwExStyle,
        PCWSTR pszClass,
        PCWSTR pszText,
        DWORD dwStyle,
        int x, int y, int cx, int cy,
        HWND hParent,
        HMENU hMenu,
        HINSTANCE hInst,
        void* pParam,
        UINT uDlgFlags = 0u,
        FWindowCreating pfnCreatingProc = nullptr) noexcept
    {
        const HWND hOwner = PreModal(hParent);
        bool bNeedEnableOwner;
        if (hOwner && hOwner != GetDesktopWindow() && IsWindowEnabled(hOwner))
        {
            bNeedEnableOwner = true;
            EnableWindow(hOwner, false);
        }
        else
            bNeedEnableOwner = false;

        if (!InternalCreateModelessDialog(dwExStyle, pszClass, pszText, dwStyle,
            x, y, cx, cy, hParent, hMenu, hInst, pParam, uDlgFlags, pfnCreatingProc))
        {
            if (bNeedEnableOwner)
                EnableWindow(hOwner, true);
            PostModal();
            return 0;
        }

        MessageLoop();
        if (bNeedEnableOwner)
            EnableWindow(hOwner, true);
        if (hParent)
            SetActiveWindow(hParent);
        PostModal();
        Destroy();
        return m_iResult;
    }

    HWND InternalCreateModelessDialog(
        DWORD dwExStyle,
        PCWSTR pszClass,
        PCWSTR pszText,
        DWORD dwStyle,
        int x, int y, int cx, int cy,
        HWND hParent,
        HMENU hMenu,
        HINSTANCE hInst,
        void* pParam,
        UINT uDlgFlags = 0u,
        FWindowCreating pfnCreatingProc = nullptr) noexcept
    {
        POINT pt;
        if (IsBitSet(uDlgFlags, DLGNCF_CENTERPARENT))
            pt = CalculateCenterWindowPosition(hParent, cx, cy);
        else if (IsBitSet(uDlgFlags, DLGNCF_CENTERSCREEN))
            pt = CalculateCenterWindowPosition(nullptr, cx, cy);
        else
            pt = { x,y };

        if (NativeCreate(dwExStyle, pszClass, pszText, dwStyle,
            pt.x, pt.y, cx, cy, hParent, hMenu, hInst, pParam, pfnCreatingProc))
        {
            HWND hFirstCtrl = GetNextDlgTabItem(m_hWnd, nullptr, false);
            if (SendMessageW(WM_INITDIALOG, (WPARAM)hFirstCtrl, (LPARAM)pParam))
            {
                hFirstCtrl = GetNextDlgTabItem(m_hWnd, nullptr, false);
                SetFocus(hFirstCtrl);
            }
        }
        return m_hWnd;
    }
};
ECK_NAMESPACE_END