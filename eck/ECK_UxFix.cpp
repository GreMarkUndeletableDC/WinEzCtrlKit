#pragma once
#include "PchInclude.h"

ECK_NAMESPACE_BEGIN
/*
NOTE 251004
2025年9月29日的更新KB5065789增加了DarkTheme子类，
所有新增样式以DarkMode_DarkTheme开头，大致的测试结果如下：
- Button、ComboBox：边框较先前（ComboBox较CFD）更浅
- Edit：含DLGFRAME样式的下边框被调亮
- Header：偏蓝色
- Link、ScrollBar、Spin：未变
- ListBox：为新增样式，暂空
- ListView：组相关修改
- Progress、Rebar、Status、ToolBar、ToolTip：未详细测试，似乎暗色支持已较好
- Tab：改为单线边框
- TaskDialog：部分部件（包括文本样式）仍然不支持暗色
- TreeView：未详细测试，加减号未变，项目为奇怪的浅蓝色
列表中不存在的项目均未新增对应DarkTheme样式

除上面提到的资源更新外，文件对话框的暗色处理方式似乎也已修改，导致先前的HOOK不兼容，
此问题已在d2b969522706de66bc7937bcbec4b6e43103416e的提交中修正（10月2日）。
本次重新测试ToolBar暗色，DarkMode_XxxBBComposited的扩展按钮高度似乎存在问题，
因此暂时维持当前方案。
总体而言暂时没有必要移动到新的主题上，待后续新的DarkTheme完善后再做调整。
届时需要将ToolBar从需设置主题的控件类列表中移除。
*/

// 未在SDK中定义的部件和状态代码
enum
{
    //===部件===
    // Status
    STATUSBAR_PART_COMMON = 0,
    STATUSBAR_PART_PANE = 1,
    STATUSBAR_PART_GRIPPERPANE = 2,
    STATUSBAR_PART_GRIPPER = 3,
};

#if !ECK_OPT_NO_DARKMODE
using FOpenThemeData = HTHEME(WINAPI*)(HWND, PCWSTR);
using FDrawThemeText = HRESULT(WINAPI*)(HTHEME, HDC, int, int, PCWSTR, int, DWORD, DWORD, const RECT*);
using FDrawThemeTextEx = HRESULT(WINAPI*)(HTHEME, HDC, int, int, PCWSTR, int, DWORD, RECT*, const DTTOPTS*);
using FOpenThemeDataForDpi = HTHEME(WINAPI*)(HWND, PCWSTR, UINT);
using FDrawThemeBackgroundEx = HRESULT(WINAPI*)(HTHEME, HDC, int, int, const RECT*, const DTBGOPTS*);
using FDrawThemeBackground = HRESULT(WINAPI*)(HTHEME, HDC, int, int, const RECT*, const RECT*);
using FGetThemeColor = HRESULT(WINAPI*)(HTHEME, int, int, int, COLORREF*);
using FCloseThemeData = HRESULT(WINAPI*)(HTHEME);
using FDrawThemeParentBackground = HRESULT(WINAPI*)(HWND, HDC, const RECT*);
using FGetThemePartSize = HRESULT(WINAPI*)(HTHEME, HDC, int, int, const RECT*, THEMESIZE, SIZE*);
using FSoftModalMessageBox = int(WINAPI*)(void*/* _MSGBOXDATA* */);

static FOpenNcThemeData         s_pfnOpenNcThemeData{};// 以序号导出
static FOpenThemeData           s_pfnOpenThemeData{ OpenThemeData };
static FDrawThemeText           s_pfnDrawThemeText{ DrawThemeText };
static FDrawThemeTextEx         s_pfnDrawThemeTextEx{ DrawThemeTextEx };
static FOpenThemeDataForDpi     s_pfnOpenThemeDataForDpi{};// DPI API引入较晚，动态加载之
static FDrawThemeBackgroundEx   s_pfnDrawThemeBackgroundEx{ DrawThemeBackgroundEx };
static FDrawThemeBackground     s_pfnDrawThemeBackground{ DrawThemeBackground };
static FGetThemeColor           s_pfnGetThemeColor{ GetThemeColor };
static FCloseThemeData          s_pfnCloseThemeData{ CloseThemeData };
static FDrawThemeParentBackground   s_pfnDrawThemeParentBackground{ DrawThemeParentBackground };
static FGetThemePartSize        s_pfnGetThemePartSize{ GetThemePartSize };
// Not Ux, but necessary.
static FSoftModalMessageBox     s_pfnSoftModalMessageBox{};

enum class ThemeType
{
    Invalid,
    Button,
    TaskDialog,     // +TaskDialogStyle
    Tab,
    // 附带一个ItemsView::ListView主题，用于绘制背景
    // 不使用DarkMode::ToolBar，因为它的某些部件不正确
    ToolBar,
    AeroWizard,     // +AeroWizardStyle
    DateTimePicker, // 附带一个DarkMode_CFD::ComboBox主题，用于绘制背景和下拉按钮
    ListView,       // +ItemsView
    Link,
    Header,         // 附带亮色版主题，弥补暗色没有过滤器按钮和溢出按钮的不足
    TextStyle,
    Progress,       // +Indeterminate::Progress
    ControlPanel,   // +ControlPanelStyle
    MonthCalendar,
    StatusBar,      // +StatusBarStyle
    Menu,
};

struct THEME_INFO
{
    int cRef;
    ThemeType eType;
    HTHEME hThemeExtra;
    HWND hWnd;
};

// 主题记录集
static std::unordered_map<HTHEME, THEME_INFO> s_hsThemeMap{};
// 主题记录集读写锁
static CSrwLock s_LkThemeMap{};
// 若找不到记录，此常量作为占位
constexpr THEME_INFO InvalidThemeInfo{ .eType = ThemeType::Invalid };

// 查询主题信息。此函数返回引用，但在主题句柄被使用期间一定有效
EckInline const THEME_INFO& UxfpGetThemeInformation(HTHEME hTheme) noexcept
{
    const auto it = s_hsThemeMap.find(hTheme);
    return it != s_hsThemeMap.end() ? it->second : InvalidThemeInfo;
}

// 注册主题句柄
static void UxfpOnThemeOpen(HWND hWnd, HTHEME hTheme, PCWSTR pszClassList) noexcept
{
    if (!hTheme)
        return;
    /*EckDbgPrintFormat(L"UxfpOnThemeOpen: hWnd = %p, hTheme = %p, pszClassList = %s",
        hWnd, hTheme, pszClassList);*/
    ThemeType eType;
    if (EckIsStartWithConstStringIW(pszClassList, L"Button"))
        eType = ThemeType::Button;
    else if (EckIsStartWithConstStringIW(pszClassList, L"TaskDialog"))
        eType = ThemeType::TaskDialog;
    else if (TcsEqualI(pszClassList, L"Tab"))
        eType = ThemeType::Tab;
    else if (TcsEqualI(pszClassList, L"ToolBar"))
        eType = ThemeType::ToolBar;
    else if (EckIsStartWithConstStringIW(pszClassList, L"AeroWizard"))
        eType = ThemeType::AeroWizard;
    else if (TcsEqualI(pszClassList, L"DatePicker"))
        eType = ThemeType::DateTimePicker;
    else if (TcsStringI(pszClassList, L"ListView") ||
        TcsEqualI(pszClassList, L"ItemsView"))
        eType = ThemeType::ListView;
    else if (TcsEqualI(pszClassList, L"Link"))
        eType = ThemeType::Link;
    else if (TcsStringI(pszClassList, L"Header"))
        eType = ThemeType::Header;
    else if (TcsEqualI(pszClassList, L"TextStyle"))
        eType = ThemeType::TextStyle;
    else if (TcsEqualI(pszClassList, L"Progress") ||
        TcsEqualI(pszClassList, L"Indeterminate::Progress"))
        eType = ThemeType::Progress;
    else if (EckIsStartWithConstStringIW(pszClassList, L"ControlPanel"))
        eType = ThemeType::ControlPanel;
    else if (TcsEqualI(pszClassList, L"MonthCal"))
        eType = ThemeType::MonthCalendar;
    else if (EckIsStartWithConstStringIW(pszClassList, L"Status"))
        eType = ThemeType::StatusBar;
    else if (TcsEqualI(pszClassList, L"Menu"))
        eType = ThemeType::Menu;
    else
        eType = ThemeType::Invalid;
    if (eType != ThemeType::Invalid)
    {
        CSrwWriteGuard _{ s_LkThemeMap };
        auto& e = s_hsThemeMap[hTheme];
        e.eType = eType;
        if (!e.cRef)
        {
            switch (eType)
            {
            case ThemeType::ToolBar:
                e.hThemeExtra = s_pfnOpenThemeData(nullptr, L"ItemsView::ListView");
                break;
            case ThemeType::DateTimePicker:
                e.hThemeExtra = s_pfnOpenThemeData(nullptr, L"DarkMode_CFD::ComboBox");
                break;
            case ThemeType::Header:
                e.hThemeExtra = s_pfnOpenThemeData(nullptr, L"Explorer::Header");
                break;
            }
            e.hWnd = hWnd;
        }
        ++e.cRef;
    }
}

// 注销主题句柄
static void UxfpOnThemeClose(HTHEME hTheme) noexcept
{
    CSrwWriteGuard _{ s_LkThemeMap };
    const auto it = s_hsThemeMap.find(hTheme);
    if (it != s_hsThemeMap.end()) [[likely]]
    {
        auto& e = it->second;
        if (e.cRef > 1)
            --e.cRef;
        else
        {
            if (e.hThemeExtra)
                s_pfnCloseThemeData(e.hThemeExtra);
            s_hsThemeMap.erase(it);
        }
    }
}

EckInlineNdCe bool UxfpIsDarkTaskDialogAvailable() noexcept
{
    return g_NtVersion.uBuild >= WINVER_11_21H2;
}

HRESULT UxfMenuInitialize(CWindow* pWnd) noexcept
{
    // 参考：https://github.com/adzm/win32-custom-menubar-aero-theme
    auto& ec = pWnd->GetEventChain();
    if (ec.FindSlot(MHI_UXF_MENU))
        return S_FALSE;
    const auto hTheme = OpenThemeData(pWnd->GetHandle(), L"Menu");
    auto Fn = [hTheme = hTheme](CWindow* pWnd, UINT uMsg,
        WPARAM wParam, LPARAM lParam, Slot& Ctx) mutable -> LRESULT
        {
            if (Ctx.IsDeleting())
            {
                CloseThemeData(hTheme);
                hTheme = nullptr;
                return 0;
            }
            switch (uMsg)
            {
            case WM_UAHDRAWMENU:
            {
                if (!ShouldAppsUseDarkMode())
                    break;
                Ctx.Processed();

                MENUBARINFO mbi;
                mbi.cbSize = sizeof(mbi);
                GetMenuBarInfo(pWnd->Handle, OBJID_MENU, 0, &mbi);
                RECT rcWindow;
                GetWindowRect(pWnd->Handle, &rcWindow);
                OffsetRect(&mbi.rcBar, -rcWindow.left, -rcWindow.top);
                DrawThemeBackground(hTheme, ((UAHMENU*)lParam)->hdc,
                    MENU_BARBACKGROUND,
                    (GetForegroundWindow() == pWnd->Handle) ? MB_ACTIVE : MB_INACTIVE,
                    &mbi.rcBar, nullptr);
            }
            return 0;
            case WM_UAHDRAWMENUITEM:
            {
                if (!ShouldAppsUseDarkMode())
                    break;
                const auto* const pudmi = (UAHDRAWMENUITEM*)lParam;

                WCHAR szText[96];
                szText[0] = L'\0';
                MENUITEMINFO mii;
                mii.cbSize = sizeof(mii);
                mii.fMask = MIIM_STRING;
                mii.dwTypeData = szText;
                mii.cch = ARRAYSIZE(szText);
                GetMenuItemInfoW(pudmi->um.hmenu, pudmi->umi.iPosition, true, &mii);
                if (mii.fType & MFT_OWNERDRAW)
                    break;
                Ctx.Processed();

                const auto uState = pudmi->dis.itemState;
                int iState;
                if (uState & ODS_SELECTED)
                    if ((uState & ODS_INACTIVE) ||
                        (uState & ODS_GRAYED))
                        iState = MBI_DISABLEDPUSHED;
                    else
                        iState = MBI_PUSHED;
                else if (uState & ODS_HOTLIGHT)
                    if ((uState & ODS_INACTIVE) ||
                        (uState & ODS_GRAYED))
                        iState = MBI_DISABLEDHOT;
                    else
                        iState = MBI_HOT;
                else
                    if ((uState & ODS_INACTIVE) ||
                        (uState & ODS_GRAYED))
                        iState = MBI_DISABLED;
                    else
                        iState = MBI_NORMAL;
                const DWORD dwDtFlags = DT_CENTER | DT_SINGLELINE | DT_VCENTER |
                    ((uState & ODS_NOACCEL) ? DT_HIDEPREFIX : 0);
                if ((uState & ODS_SELECTED) || (uState & ODS_HOTLIGHT))
                    DrawThemeBackground(hTheme, pudmi->um.hdc,
                        MENU_BARITEM, iState, &pudmi->dis.rcItem, nullptr);
                else
                    DrawThemeBackground(hTheme, pudmi->um.hdc,
                        MENU_BARBACKGROUND,
                        (GetForegroundWindow() == pWnd->Handle) ? MB_ACTIVE : MB_INACTIVE,
                        &pudmi->dis.rcItem, nullptr);
                DrawThemeText(hTheme, pudmi->um.hdc, MENU_BARITEM, iState,
                    szText, mii.cch, dwDtFlags, 0, &pudmi->dis.rcItem);
            }
            return 0;
            case WM_NCACTIVATE:
                if (IsIconic(pWnd->Handle))
                    break;
                [[fallthrough]];
            case WM_NCPAINT:
            {
                if (!ShouldAppsUseDarkMode())
                    break;
                auto TmpCtx{ Ctx };
                const auto lResult = pWnd->GetEventChain().CallNext(TmpCtx,
                    pWnd, uMsg, wParam, lParam);
                if (TmpCtx.IsProcessed())
                {
                    Ctx.Processed();
                    return lResult;
                }
                pWnd->OnMessage(uMsg, wParam, lParam);
                const auto hWnd = pWnd->Handle;

                MENUBARINFO mbi;
                mbi.cbSize = sizeof(mbi);
                if (!GetMenuBarInfo(hWnd, OBJID_MENU, 0, &mbi))
                    break;

                RECT rcClient, rcWindow;
                GetClientRect(hWnd, &rcClient);
                MapWindowRect(hWnd, nullptr, &rcClient);
                GetWindowRect(hWnd, &rcWindow);
                OffsetRect(&rcClient, -rcWindow.left, -rcWindow.top);

                RECT rcLine = rcClient;
                rcLine.bottom = rcLine.top;
                --rcLine.top;

                const auto hDC = GetWindowDC(hWnd);
                SetDCBrushColor(hDC, TcCurrent()->crButtonFace);
                FillRect(hDC, &rcLine, GetStockBrush(DC_BRUSH));
                ReleaseDC(hWnd, hDC);
                Ctx.Processed();

                if (uMsg == WM_NCACTIVATE)
                    return true;
            }
            return 0;

            case WM_CREATE:
            case WM_THEMECHANGED:
                CloseThemeData(hTheme);
                hTheme = OpenThemeData(pWnd->Handle, L"Menu");
                break;
            case WM_DESTROY:
                CloseThemeData(hTheme);
                hTheme = nullptr;
                break;
            case WM_NCDESTROY:
                UxfMenuUninitialize(pWnd);
                break;
            }
            return 0;
        };

    ec.Connect(Fn, MHI_UXF_MENU);
    return S_OK;
}

HRESULT UxfMenuUninitialize(CWindow* pWnd) noexcept
{
    return pWnd->GetEventChain().Disconnect(MHI_UXF_MENU) ? S_OK : S_FALSE;
}

/// <summary>
/// 绘制主题背景，并调整亮度
/// </summary>
/// <param name="fDelta">颜色分量的变化量，-1~1</param>
/// <param name="bInvert">是否反转颜色</param>
static HRESULT UxfpAdjustLuma(HTHEME hTheme, HDC hDC, int iPartId, int iStateId,
    _In_ const RECT* prc, _In_opt_ const DTBGOPTS* pOpt,
    float fDelta, bool bInvert = false) noexcept
{
    const bool bClip = pOpt && (pOpt->dwFlags & DTBG_CLIPRECT);
    HRESULT hr;
    int eBgType;
    GetThemeEnumValue(hTheme, iPartId, iStateId, TMT_BGTYPE, &eBgType);
    if (eBgType == BT_IMAGEFILE)
    {
        CMemoryDC DC{};
        int cxBuf, cyBuf;
        if (bClip)
        {
            // OPTIMIZATION：减少GDI+处理的像素
            cxBuf = pOpt->rcClip.right - pOpt->rcClip.left;
            cyBuf = pOpt->rcClip.bottom - pOpt->rcClip.top;
            DC.DibFromDC(hDC, cxBuf, cyBuf);
            SetWindowOrgEx(DC.GetDC(), pOpt->rcClip.left, pOpt->rcClip.top, nullptr);
        }
        else
        {
            cxBuf = prc->right - prc->left;
            cyBuf = prc->bottom - prc->top;
            DC.DibFromDC(hDC, cxBuf, cyBuf);
        }

        if (bClip)
        {
            DTBGOPTS RealOpt;
            RealOpt.dwSize = sizeof(DTBGOPTS);
            RealOpt.dwFlags = pOpt->dwFlags & ~DTBG_CLIPRECT;
            hr = s_pfnDrawThemeBackgroundEx(hTheme, DC.GetDC(),
                iPartId, iStateId, prc/*剪辑区左上角 - 窗口原点 == (0, 0)*/, &RealOpt);
        }
        else
        {
            const RECT rc{ 0,0,cxBuf,cyBuf };
            hr = s_pfnDrawThemeBackgroundEx(hTheme, DC.GetDC(),
                iPartId, iStateId, &rc, pOpt);
        }
        if (FAILED(hr))
            return hr;
        BITMAP bmp;
        GetObjectW(DC.GetBitmap(), sizeof(bmp), &bmp);
        GpBitmap* pBitmap;
        GdipCreateBitmapFromScan0(bmp.bmWidth, bmp.bmHeight, bmp.bmWidthBytes,
            PixelFormat32bppARGB, (BYTE*)bmp.bmBits, &pBitmap);
        GpImageAttributes* pIA;
        GdipCreateImageAttributes(&pIA);

        Gdiplus::ColorMatrix Mat;
        if (bInvert)
        {
            Mat =
            {
                -1, 0, 0, 0, 0,
                0, -1, 0, 0, 0,
                0, 0, -1, 0, 0,
                0, 0, 0, 1, 0,
                1 + fDelta, 1 + fDelta, 1 + fDelta, 0, 1
            };
        }
        else
        {
            Mat =
            {
                1, 0, 0, 0, 0,
                0, 1, 0, 0, 0,
                0, 0, 1, 0, 0,
                0, 0, 0, 1, 0,
                fDelta, fDelta, fDelta, 0, 1
            };
        }

        GdipSetImageAttributesColorMatrix(pIA, Gdiplus::ColorAdjustTypeDefault,
            true, &Mat, nullptr, Gdiplus::ColorMatrixFlagsDefault);
        GpGraphics* pGraphics;
        GdipCreateFromHDC(hDC, &pGraphics);
        if (bClip)
            GdipDrawImageRectRectI(pGraphics, pBitmap,
                pOpt->rcClip.left,
                pOpt->rcClip.top,
                cxBuf, cyBuf, 0, 0, cxBuf, cyBuf,
                Gdiplus::UnitPixel, pIA, nullptr, nullptr);
        else
            GdipDrawImageRectRectI(pGraphics, pBitmap,
                prc->left,
                prc->top,
                cxBuf, cyBuf, 0, 0, cxBuf, cyBuf,
                Gdiplus::UnitPixel, pIA, nullptr, nullptr);
        GdipDeleteGraphics(pGraphics);
        GdipDisposeImage(pBitmap);
        GdipDisposeImageAttributes(pIA);
        return S_OK;
    }
    else
    {
        // 特判该路径有两个原因
        // 1. Ux绘制纯色背景时使用GDI，这导致结果位图中所有像素的Alpha通道为0
        // 2. 调整一副位图的亮度显然比调整一个颜色值的亮度要慢得多，此处可作为一个优化
        COLORREF crFill;
        if (SUCCEEDED(hr = s_pfnGetThemeColor(hTheme, iPartId, iStateId,
            TMT_FILLCOLOR, &crFill)))
        {
            SetDCBrushColor(hDC, DeltaColorrefLuma(crFill, fDelta));
            if (bClip)
                FillRect(hDC, &pOpt->rcClip, GetStockBrush(DC_BRUSH));
            else
                FillRect(hDC, prc, GetStockBrush(DC_BRUSH));
            return S_OK;
        }
        return hr;
    }
}

// 取主题颜色，主要是文本颜色
static HRESULT UxfpGetThemeColor(const THEME_INFO& ti, const ThreadContext* ptc,
    HTHEME hTheme, int iPartId, int iStateId, int iPropId, _Out_ COLORREF& cr) noexcept
{
    switch (ti.eType)
    {
    case ThemeType::Button:
        switch (iPartId)
        {
        case BP_CHECKBOX:
        case BP_GROUPBOX:
        case BP_RADIOBUTTON:
            if (iPropId == TMT_TEXTCOLOR)
            {
                cr = ptc->crText;
                return S_OK;
            }
            break;
        case BP_COMMANDLINK:
            if (iPropId == TMT_TEXTCOLOR)
            {
                s_pfnGetThemeColor(hTheme, iPartId, iStateId, iPropId, &cr);
                if (iStateId == CMDLS_PRESSED)
                    cr = AdjustColorrefLuma(cr, 500);
                else
                    cr = AdjustColorrefLuma(cr, 160);
                return S_OK;
            }
            break;
        }
        break;
    case ThemeType::Tab:
        if (iPropId == TMT_TEXTCOLOR)
        {
            cr = ptc->crText;
            return S_OK;
        }
        break;
    case ThemeType::ToolBar:
        if (iStateId != TS_DISABLED)
        {
            cr = ptc->crText;
            return S_OK;
        }
        break;
    case ThemeType::TaskDialog:
        switch (iPartId)
        {
        case TDLG_CONTENTPANE:
        case TDLG_EXPANDEDCONTENT:
        case TDLG_EXPANDOTEXT:
        case TDLG_VERIFICATIONTEXT:
        case TDLG_FOOTNOTEPANE:
        case TDLG_RADIOBUTTONPANE:
        {
            if (iPropId == TMT_TEXTCOLOR)
            {
                cr = ptc->crText;
                return S_OK;
            }
        }
        break;

        case TDLG_MAININSTRUCTIONPANE:
            cr = ptc->crBlue1;
            return S_OK;
        }
        break;
    case ThemeType::AeroWizard:
        switch (iPartId)
        {
        case AW_TITLEBAR:
            if (iPropId == TMT_TEXTCOLOR)
            {
                cr = ptc->crText;
                return S_OK;
            }
            break;
        case AW_HEADERAREA:
        {
            if (iPropId == TMT_TEXTCOLOR)
            {
                cr = ptc->crBlue1;
                return S_OK;
            }
            else if (iPropId == TMT_FILLCOLOR)
            {
                cr = ptc->crBack;
                return S_OK;
            }
        }
        break;
        case AW_CONTENTAREA:
            if (iPropId == TMT_TEXTCOLOR)
            {
                cr = ptc->crText;
                return S_OK;
            }
            else if (iPropId == TMT_FILLCOLOR)
            {
                cr = ptc->crBack;
                return S_OK;
            }
            break;
        }
        break;
    case ThemeType::DateTimePicker:
        switch (iPartId)
        {
        case DP_DATETEXT:
        {
            switch (iStateId)
            {
            case DPDB_DISABLED:
                cr = 0x3f3f3f;
                break;
            default:
                cr = ptc->crText;
                break;
            }
        }
        return S_OK;
        }
        break;
    case ThemeType::Link:
        switch (iPartId)
        {
        case LP_HYPERLINK:
            if (iPropId == TMT_TEXTCOLOR)
            {
                const auto hr = s_pfnGetThemeColor(hTheme, iPartId, iStateId, iPropId, &cr);
                cr = AdjustColorrefLuma(cr, 200);
                return hr;
            }
            break;
        }
        break;
    case ThemeType::ListView:
        switch (iPartId)
        {
        case LVP_GROUPHEADER:
        {
            switch (iPropId)
            {
            case TMT_HEADING1TEXTCOLOR:
                cr = ptc->crBlue1;
                return S_OK;
            case TMT_TEXTCOLOR:
            case TMT_BODYTEXTCOLOR:
            case TMT_HEADING2TEXTCOLOR:
                cr = ptc->crText;
                return S_OK;
            }
        }
        break;
        case LVP_GROUPHEADERLINE:
        {
            const auto hr = s_pfnGetThemeColor(hTheme, iPartId, iStateId, iPropId, &cr);
            cr = AdjustColorrefLuma(cr, 300);
            return hr;
        }
        }
        break;
    case ThemeType::TextStyle:
        switch (iPartId)
        {
        case TEXT_MAININSTRUCTION:
        case TEXT_INSTRUCTION:
            if (iPropId == TMT_TEXTCOLOR)
            {
                cr = ptc->crBlue1;
                return S_OK;
            }
            break;
        case TEXT_BODYTITLE:
        case TEXT_BODYTEXT:
        case TEXT_SECONDARYTEXT:
        case TEXT_LABEL:
            if (iPropId == TMT_TEXTCOLOR)
            {
                cr = ptc->crText;
                return S_OK;
            }
            break;
        case TEXT_HYPERLINKTEXT:
            if (iPropId == TMT_TEXTCOLOR)
            {
                const auto hr = s_pfnGetThemeColor(hTheme, iPartId, iStateId, iPropId, &cr);
                cr = AdjustColorrefLuma(cr, 200);
                return hr;
            }
            break;
        }
        break;
    case ThemeType::ControlPanel:
        switch (iPartId)
        {
        case CPANEL_CONTENTPANE:
        case CPANEL_LARGECOMMANDAREA:
        case CPANEL_SMALLCOMMANDAREA:
            if (iPropId == TMT_FILLCOLOR)
            {
                cr = ptc->crBack;
                return S_OK;
            }
            break;
        case CPANEL_BODYTEXT:
        case CPANEL_BODYTITLE:
        case CPANEL_CONTENTPANELABEL:
        case CPANEL_MESSAGETEXT:
            if (iPropId == TMT_TEXTCOLOR)
            {
                cr = ptc->crText;
                return S_OK;
            }
            break;
        case CPANEL_TITLE:
            if (iPropId == TMT_TEXTCOLOR)
            {
                cr = ptc->crBlue1;
                return S_OK;
            }
            break;
        case CPANEL_HELPLINK:
        case CPANEL_TASKLINK:
        case CPANEL_CONTENTLINK:
        case CPANEL_BUTTON:
            if (iPropId == TMT_TEXTCOLOR)
            {
                const auto hr = s_pfnGetThemeColor(hTheme, iPartId, iStateId, iPropId, &cr);
                cr = AdjustColorrefLuma(cr, 200);
                return hr;
            }
            break;
        }
        break;
    case ThemeType::MonthCalendar:
        if (iPropId == TMT_TEXTCOLOR)
        {
            switch (iPartId)
            {
            case MC_GRIDCELL:
                switch (iStateId)
                {
                case 0:
                case MCGC_HASSTATE:
                case MCGC_SELECTED:
                    cr = ptc->crText;
                    return S_OK;
                default:
                    s_pfnGetThemeColor(hTheme, iPartId, iStateId, iPropId, &cr);
                    cr = AdjustColorrefLuma(cr, 200);
                    return S_OK;
                }
                break;
            case MC_GRIDCELLUPPER:
                switch (iStateId)
                {
                case 0:
                case MCGCU_SELECTED:
                    cr = ptc->crText;
                    return S_OK;
                case MCGC_HASSTATE:
                    cr = ptc->crGray1;
                    return S_OK;
                default:
                    s_pfnGetThemeColor(hTheme, iPartId, iStateId, iPropId, &cr);
                    cr = AdjustColorrefLuma(cr, 200);
                    return S_OK;
                }
            }
        }
        break;
    case ThemeType::StatusBar:
        if (iPropId == TMT_TEXTCOLOR)
        {
            cr = ptc->crText;
            return S_OK;
        }
        break;
    case ThemeType::Menu:
        switch (iPartId)
        {
        case MENU_BARITEM:
            if (iPropId == TMT_TEXTCOLOR)
            {
                switch (iStateId)
                {
                case 0:
                case MBI_NORMAL:
                case MBI_HOT:
                case MBI_PUSHED:
                    cr = ptc->crText;
                    return S_OK;
                case MBI_DISABLED:
                case MBI_DISABLEDHOT:
                case MBI_DISABLEDPUSHED:
                    cr = ptc->crGray1;
                    return S_OK;
                }
            }
            break;
        }
        break;
    }
    return E_NOTIMPL;
}

// 绘制主题背景
static HRESULT UxfpDrawThemeBackground(const THEME_INFO& ti, const ThreadContext* ptc,
    HTHEME hTheme, HDC hDC, int iPartId, int iStateId,
    _In_ const RECT* prc, _In_opt_ const DTBGOPTS* pOptions) noexcept
{
    switch (ti.eType)
    {
    case ThemeType::TaskDialog:
        if (UxfpIsDarkTaskDialogAvailable())
            switch (iPartId)
            {
            case TDLG_SECONDARYPANEL:
                return s_pfnDrawThemeBackgroundEx(hTheme, hDC, TDLG_FOOTNOTEPANE, iStateId,
                    prc, pOptions);
            case TDLG_FOOTNOTESEPARATOR:
                return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, -0.67f);
            }
        else// Win10任务对话框(或整个DUser？)实际上使用ControlPanelStyle绘制主次面板
            switch (iPartId)
            {
            case TDLG_PRIMARYPANEL:
                return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, -0.9f);
            case TDLG_MAININSTRUCTIONPANE:
            case TDLG_CONTENTPANE:
            case TDLG_EXPANDEDCONTENT:
            case TDLG_COMMANDLINKPANE:
            case TDLG_CONTROLPANE:
            case TDLG_FOOTNOTEAREA:
            case TDLG_FOOTNOTEPANE:
            case TDLG_EXPANDEDFOOTERAREA:
            case TDLG_SECONDARYPANEL:
                return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, -0.79f);
            case TDLG_FOOTNOTESEPARATOR:
                return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, -0.67f);
            }
        break;
    case ThemeType::Button:
        switch (iPartId)
        {
        case BP_COMMANDLINKGLYPH:
            return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, 0.4f);
        case BP_COMMANDLINK:
            return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, 0.9f);
        }
        break;
    case ThemeType::Tab:
        switch (iPartId)
        {
        case TABP_TABITEM:
        case TABP_TABITEMLEFTEDGE:
        case TABP_TABITEMRIGHTEDGE:
        case TABP_TABITEMBOTHEDGE:
        case TABP_TOPTABITEM:
        case TABP_TOPTABITEMLEFTEDGE:
        case TABP_TOPTABITEMRIGHTEDGE:
        case TABP_TOPTABITEMBOTHEDGE:
        {
            float f;
            switch (iStateId)
            {
            case TIS_NORMAL:    f = -0.75f; break;
            case TIS_HOT:       f = -0.8f;  break;
            case TIS_FOCUSED:
            case TIS_SELECTED:  f = -0.86f; break;
            case TIS_DISABLED:  f = -0.6f;  break;
            default:            return E_INVALIDARG;
            }

            if (iStateId == TIS_SELECTED)
            {
                DTBGOPTS NewOpt;
                NewOpt.dwSize = sizeof(DTBGOPTS);
                NewOpt.dwFlags = (pOptions ? pOptions->dwFlags : 0) | DTBG_CLIPRECT;
                NewOpt.rcClip = *prc;
                --NewOpt.rcClip.bottom;// 底部貌似有一条线，会遮挡一像素边框
                if (pOptions && pOptions->dwFlags & DTBG_CLIPRECT)
                    IntersectRect(NewOpt.rcClip, NewOpt.rcClip, pOptions->rcClip);
                const auto hr = UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, &NewOpt, f);
                if (hr == S_OK)// Exclude S_FALSE.
                {
                    const auto sdc = SaveDcClip(hDC);
                    IntersectClipRect(hDC, NewOpt.rcClip.left, NewOpt.rcClip.top,
                        NewOpt.rcClip.right, NewOpt.rcClip.bottom);
                    FrameRect(hDC, prc, GetStockBrush(GRAY_BRUSH));
                    RestoreDcClip(hDC, sdc);
                }
                return hr;
            }
            else
                return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, f);
        }
        break;
        case TABP_PANE:
        case TABP_BODY:
        case TABP_AEROWIZARDBODY:
        {
            const auto hr = UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, -0.86f);
            if (hr == S_OK)// Exclude S_FALSE.
            {
                if (pOptions && pOptions->dwFlags & DTBG_CLIPRECT)
                {
                    const auto sdc = SaveDcClip(hDC);
                    IntersectClipRect(hDC, pOptions->rcClip);
                    FrameRect(hDC, prc, GetStockBrush(GRAY_BRUSH));
                    RestoreDcClip(hDC, sdc);
                }
                else
                    FrameRect(hDC, prc, GetStockBrush(GRAY_BRUSH));
            }
            return hr;
        }
        break;
        }
        break;
    case ThemeType::ListView:
        switch (iPartId)
        {
        case LVP_GROUPHEADERLINE:
            return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, 0.3f);
        }
        break;
    case ThemeType::ToolBar:
    {
        if (iPartId == 0 && iStateId == 0)// 指示正在填充整个控件的背景
        {
            SetDCBrushColor(hDC, ptc->crBack);
            if (pOptions && pOptions->dwFlags & DTBG_CLIPRECT)
            {
                const auto sdc = SaveDcClip(hDC);
                IntersectClipRect(hDC, pOptions->rcClip);
                FillRect(hDC, prc, GetStockBrush(DC_BRUSH));
                RestoreDcClip(hDC, sdc);
            }
            else
                FillRect(hDC, prc, GetStockBrush(DC_BRUSH));
            return S_OK;
        }

        switch (iPartId)
        {
        case TP_BUTTON:
        case TP_DROPDOWNBUTTON:
        case TP_SPLITBUTTON:
        {
            switch (iStateId)
            {
            case TS_NORMAL:
            {
                SetDCBrushColor(hDC, ptc->crBack);
                if (pOptions && (pOptions->dwFlags & DTBG_CLIPRECT))
                    FillRect(hDC, &pOptions->rcClip, GetStockBrush(DC_BRUSH));
                else
                    FillRect(hDC, prc, GetStockBrush(DC_BRUSH));
            }
            return S_OK;
            case TS_DISABLED:
                iStateId = LISS_SELECTEDNOTFOCUS;
                break;
            case TS_CHECKED:
                iStateId = LISS_SELECTED;
                break;
            case TS_NEARHOT:
            case TS_OTHERSIDEHOT:
                iStateId = LISS_HOT;
                break;
            }
            iPartId = LVP_LISTITEM;
        }
        return s_pfnDrawThemeBackgroundEx(ti.hThemeExtra, hDC, iPartId, iStateId, prc, pOptions);

        default:
            return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, 0.7f);
        }
    }
    break;
    case ThemeType::AeroWizard:
        switch (iPartId)
        {
        case AW_HEADERAREA:
        case AW_CONTENTAREA:
        {
            SetDCBrushColor(hDC, ptc->crBack);
            if (pOptions && pOptions->dwFlags & DTBG_CLIPRECT)
                FillRect(hDC, &pOptions->rcClip, GetStockBrush(DC_BRUSH));
            else
                FillRect(hDC, prc, GetStockBrush(DC_BRUSH));
        }
        return S_OK;
        case AW_COMMANDAREA:
        {
            SetDCBrushColor(hDC, ptc->crButtonFace);
            if (pOptions && pOptions->dwFlags & DTBG_CLIPRECT)
                FillRect(hDC, &pOptions->rcClip, GetStockBrush(DC_BRUSH));
            else
                FillRect(hDC, prc, GetStockBrush(DC_BRUSH));
        }
        return S_OK;
        }
        break;
    case ThemeType::DateTimePicker:
        switch (iPartId)
        {
        case DP_DATEBORDER:
        {
            const auto* const pClipRect =
                pOptions && (pOptions->dwFlags & DTBG_CLIPRECT) ?
                &pOptions->rcClip : nullptr;
            return s_pfnDrawThemeBackground(ti.hThemeExtra, hDC,
                CP_READONLY, 1, prc, pClipRect);
        }
        case DP_SHOWCALENDARBUTTONRIGHT:
            if (iStateId != DPSCBR_DISABLED)
            {
                const auto* const pClipRect =
                    pOptions && (pOptions->dwFlags & DTBG_CLIPRECT) ?
                    &pOptions->rcClip : nullptr;
                if (iStateId != DPSCBR_NORMAL)
                {
                    if (HRESULT hr; FAILED(hr = s_pfnDrawThemeBackground(ti.hThemeExtra,
                        hDC, CP_READONLY, iStateId, prc, pClipRect)))
                        return hr;
                }
                return s_pfnDrawThemeBackground(hTheme, hDC,
                    DP_SHOWCALENDARBUTTONRIGHT, DPSCBR_NORMAL, prc, pClipRect);
            }
            break;
        }
        break;
    case ThemeType::Header:
        switch (iPartId)
        {
        case 0:
            if (iStateId == 0)
            {
                if (FAILED(s_pfnDrawThemeBackgroundEx(hTheme, hDC,
                    iPartId, iStateId, prc, pOptions)))
                {
                    SetDCBrushColor(hDC, ptc->crBack);
                    if (pOptions && pOptions->dwFlags & DTBG_CLIPRECT)
                        FillRect(hDC, &pOptions->rcClip, GetStockBrush(DC_BRUSH));
                    else
                        FillRect(hDC, prc, GetStockBrush(DC_BRUSH));
                }
                return S_OK;
            }
            break;
        case HP_HEADERDROPDOWNFILTER:
            return UxfpAdjustLuma(ti.hThemeExtra, hDC, iPartId, iStateId,
                prc, pOptions, iStateId != HDDFS_HOT ? 0.7f : -0.4f);
        case HP_HEADERSORTARROW:
            return UxfpAdjustLuma(ti.hThemeExtra, hDC, iPartId, iStateId,
                prc, pOptions, 0.f, true);
        }
        break;
    case ThemeType::Progress:
        switch (iPartId)
        {
        case PP_BAR:
        case PP_BARVERT:
        case PP_TRANSPARENTBAR:
        case PP_TRANSPARENTBARVERT:
            return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, -0.45f);
        case PP_PULSEOVERLAY:
        case PP_PULSEOVERLAYVERT:
            return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, -0.2f);
        }
        break;
    case ThemeType::ControlPanel:
        switch (iPartId)
        {
        case CPANEL_CONTENTPANE:
            SetDCBrushColor(hDC, ptc->crBack);
            if (pOptions && pOptions->dwFlags & DTBG_CLIPRECT)
                FillRect(hDC, &pOptions->rcClip, GetStockBrush(DC_BRUSH));
            else
                FillRect(hDC, prc, GetStockBrush(DC_BRUSH));
            return S_OK;
        case CPANEL_LARGECOMMANDAREA:
        case CPANEL_SMALLCOMMANDAREA:
            return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, -0.79f);
        }
        break;
    case ThemeType::MonthCalendar:
        switch (iPartId)
        {
        case MC_BACKGROUND:
        case MC_GRIDBACKGROUND:
            SetDCBrushColor(hDC, ptc->crBack);
            if (pOptions && pOptions->dwFlags & DTBG_CLIPRECT)
                FillRect(hDC, &pOptions->rcClip, GetStockBrush(DC_BRUSH));
            else
                FillRect(hDC, prc, GetStockBrush(DC_BRUSH));
            return S_OK;
        case MC_GRIDCELLBACKGROUND:
            return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, 0.5f);
        case MC_NAVNEXT:
        case MC_NAVPREV:
            return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, 0.7f);
        }
        break;
    case ThemeType::StatusBar:
        switch (iPartId)
        {
        case STATUSBAR_PART_COMMON:
            return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, 0.1f, true);
        case STATUSBAR_PART_PANE:
            return UxfpAdjustLuma(hTheme, hDC, iPartId, iStateId, prc, pOptions, 0.1f, true);
        }
        break;
    case ThemeType::Menu:
        switch (iPartId)
        {
        case MENU_BARBACKGROUND:
            SetDCBrushColor(hDC, ptc->crBack);
            if (pOptions && (pOptions->dwFlags & DTBG_CLIPRECT))
                FillRect(hDC, &pOptions->rcClip, GetStockBrush(DC_BRUSH));
            else
                FillRect(hDC, prc, GetStockBrush(DC_BRUSH));
            return S_OK;
        case MENU_BARITEM:
            SetDCBrushColor(hDC, ptc->crButtonFace);
            if (pOptions && (pOptions->dwFlags & DTBG_CLIPRECT))
                FillRect(hDC, &pOptions->rcClip, GetStockBrush(DC_BRUSH));
            else
                FillRect(hDC, prc, GetStockBrush(DC_BRUSH));
            return S_OK;
        }
    }
    return E_NOTIMPL;
}

static PCWSTR UxfpFixupClassList(PCWSTR pszClassList) noexcept
{
    if (TcsEqualI(pszClassList, L"Combobox"))
        return L"DarkMode_CFD::Combobox";
    else if (TcsEqualI(pszClassList, L"Edit"))
        return L"DarkMode_CFD::Edit";
    else if (UxfpIsDarkTaskDialogAvailable() &&
        EckIsStartWithConstStringIW(pszClassList, L"TaskDialog"))
        return L"DarkMode_Explorer::TaskDialog";
    else
        return pszClassList;
}

// 某些控件使用此函数填充背景，仅父窗口实现WM_ERASEBKGND时成功，这里追加未实现的处理
static HRESULT WINAPI NewDrawThemeParentBackground(HWND hWnd, HDC hDC, const RECT* prc)
{
    const auto hr = s_pfnDrawThemeParentBackground(hWnd, hDC, prc);
    if (hr != S_OK)// Include S_FALSE.
    {
        if (!ShouldAppsUseDarkMode())
            return hr;
        const auto* const ptc = TcCurrent();
        if (!ptc)
            return hr;
        RECT rc;
        if (!prc)
        {
            GetClipBox(hDC, &rc);
            prc = &rc;
        }
        SetDCBrushColor(hDC, ptc->crBack);
        FillRect(hDC, prc, GetStockBrush(DC_BRUSH));
    }
    return S_OK;
}

// 非客户区滚动条
static HTHEME WINAPI NewOpenNcThemeData(HWND hWnd, PCWSTR pszClassList)
{
    if (TcsEqualI(pszClassList, L"ScrollBar"))
        return s_pfnOpenNcThemeData(nullptr, L"Explorer::ScrollBar");
    else [[likely]]
        return s_pfnOpenNcThemeData(hWnd, pszClassList);
}

static HTHEME WINAPI NewOpenThemeData(HWND hWnd, PCWSTR pszClassList)
{
    const auto* const ptc = TcCurrent();
    if (!ptc || !ptc->bEnableDarkModeHook)
        return s_pfnOpenThemeData(hWnd, pszClassList);
    if (ShouldAppsUseDarkMode())
        pszClassList = UxfpFixupClassList(pszClassList);
    const auto hTheme = s_pfnOpenThemeData(hWnd, pszClassList);
    UxfpOnThemeOpen(hWnd, hTheme, pszClassList);
    return hTheme;
}

static HTHEME WINAPI NewOpenThemeDataForDpi(HWND hWnd, PCWSTR pszClassList, UINT uDpi)
{
    const auto* const ptc = TcCurrent();
    if (!ptc || !ptc->bEnableDarkModeHook)
        return s_pfnOpenThemeData(hWnd, pszClassList);
    if (ShouldAppsUseDarkMode())
        pszClassList = UxfpFixupClassList(pszClassList);
    const auto hTheme = s_pfnOpenThemeDataForDpi(hWnd, pszClassList, uDpi);
    UxfpOnThemeOpen(hWnd, hTheme, pszClassList);
    return hTheme;
}

static HRESULT WINAPI NewDrawThemeText(HTHEME hTheme, HDC hDC, int iPartId, int iStateId,
    PCWSTR pszText, int cchText, DWORD dwTextFlags, DWORD dwTextFlags2, const RECT* pRect)
{
    if (ShouldAppsUseDarkMode() && !(dwTextFlags & DT_CALCRECT))
    {
        COLORREF cr;
        s_LkThemeMap.EnterRead();
        const auto b = SUCCEEDED(UxfpGetThemeColor(UxfpGetThemeInformation(hTheme), TcCurrent(),
            hTheme, iPartId, iStateId, TMT_TEXTCOLOR, cr));
        s_LkThemeMap.LeaveRead();
        if (b)
        {
            DTTOPTS dtto;
            dtto.dwSize = sizeof(DTTOPTS);
            dtto.dwFlags = DTT_TEXTCOLOR;
            dtto.crText = cr;
            return s_pfnDrawThemeTextEx(hTheme, hDC, iPartId, iStateId,
                pszText, cchText, dwTextFlags, (RECT*)pRect, &dtto);
        }
    }
    return s_pfnDrawThemeText(hTheme, hDC, iPartId, iStateId, pszText, cchText,
        dwTextFlags, dwTextFlags2, pRect);
}

// comctl32!SHThemeDrawText调用DrawThemeTextEx，若失败，回落到DrawTextW
static HRESULT WINAPI NewDrawThemeTextEx(HTHEME hTheme, HDC hDC, int iPartId, int iStateId,
    PCWSTR pszText, int cchText, DWORD dwTextFlags, RECT* pRect, const DTTOPTS* pOptions)
{
    DTTOPTS NewOpt;
    if (ShouldAppsUseDarkMode() && !(dwTextFlags & DT_CALCRECT))
    {
        if (!pOptions || (pOptions->dwFlags & DTT_COLORPROP) ||
            !(pOptions->dwFlags & DTT_TEXTCOLOR))// 未指定颜色
        {
            CSrwReadGuard _{ s_LkThemeMap };
            if (SUCCEEDED(UxfpGetThemeColor(UxfpGetThemeInformation(hTheme),
                TcCurrent(), hTheme, iPartId, iStateId,
                (pOptions && (pOptions->dwFlags & DTT_COLORPROP)) ?
                pOptions->iColorPropId : TMT_TEXTCOLOR, NewOpt.crText)))
            {
                if (pOptions)
                {
                    const auto t = NewOpt.crText;
                    NewOpt = *pOptions;
                    NewOpt.dwFlags |= DTT_TEXTCOLOR;
                    NewOpt.dwFlags &= ~DTT_COLORPROP;
                    NewOpt.crText = t;
                }
                else
                {
                    NewOpt.dwSize = sizeof(DTTOPTS);
                    NewOpt.dwFlags = DTT_TEXTCOLOR;
                }
                pOptions = &NewOpt;
            }
        }
    }
    return s_pfnDrawThemeTextEx(hTheme, hDC, iPartId, iStateId, pszText, cchText,
        dwTextFlags, pRect, pOptions);
}

static HRESULT WINAPI NewDrawThemeBackgroundEx(HTHEME hTheme, HDC hDC, int iPartId, int iStateId,
    const RECT* pRect, const DTBGOPTS* pOptions)
{
    if (ShouldAppsUseDarkMode())
    {
        CSrwReadGuard _{ s_LkThemeMap };
        if (SUCCEEDED(UxfpDrawThemeBackground(UxfpGetThemeInformation(hTheme), TcCurrent(),
            hTheme, hDC, iPartId, iStateId, pRect, pOptions)))
            return S_OK;
    }
    return s_pfnDrawThemeBackgroundEx(hTheme, hDC, iPartId, iStateId, pRect, pOptions);
}

static HRESULT WINAPI NewDrawThemeBackground(HTHEME hTheme, HDC hDC, int iPartId, int iStateId,
    const RECT* pRect, const RECT* pClipRect)
{
    if (ShouldAppsUseDarkMode())
    {
        DTBGOPTS Options;
        Options.dwSize = sizeof(DTBGOPTS);
        if (pClipRect)
        {
            Options.dwFlags = DTBG_CLIPRECT;
            Options.rcClip = *pClipRect;
        }
        else
            Options.dwFlags = 0;
        CSrwReadGuard _{ s_LkThemeMap };
        if (SUCCEEDED(UxfpDrawThemeBackground(UxfpGetThemeInformation(hTheme), TcCurrent(),
            hTheme, hDC, iPartId, iStateId, pRect, &Options)))
            return S_OK;
    }
    return s_pfnDrawThemeBackground(hTheme, hDC, iPartId, iStateId, pRect, pClipRect);
}

static HRESULT WINAPI NewGetThemeColor(HTHEME hTheme, int iPartId, int iStateId,
    int iPropId, COLORREF* pColor)
{
    if (ShouldAppsUseDarkMode())
    {
        CSrwReadGuard _{ s_LkThemeMap };
        if (SUCCEEDED(UxfpGetThemeColor(UxfpGetThemeInformation(hTheme), TcCurrent(),
            hTheme, iPartId, iStateId, iPropId, *pColor)))
            return S_OK;
    }
    return s_pfnGetThemeColor(hTheme, iPartId, iStateId, iPropId, pColor);
}

static HRESULT WINAPI NewCloseThemeData(HTHEME hTheme)
{
    UxfpOnThemeClose(hTheme);
    return s_pfnCloseThemeData(hTheme);
}

// 修正表头溢出按钮大小
static HRESULT WINAPI NewGetThemePartSize(HTHEME hTheme, HDC hDC, int iPartId, int iStateId,
    const RECT* prc, THEMESIZE eSize, SIZE* psz)
{
    {
        CSrwReadGuard _{ s_LkThemeMap };
        const auto& ti = UxfpGetThemeInformation(hTheme);
        if (ti.eType == ThemeType::Header)
            switch (iPartId)
            {
            case HP_HEADEROVERFLOW:
            {
                int iDpi;
                if (hDC)
                    iDpi = GetDeviceCaps(hDC, LOGPIXELSX);
                else if (ti.hWnd)
                    iDpi = GetDpi(ti.hWnd);
                else
                    iDpi = USER_DEFAULT_SCREEN_DPI;
                psz->cx = DpiScale(16, iDpi);
                psz->cy = DpiScale(32, iDpi);
            }
            return S_OK;
            }
    }
    return s_pfnGetThemePartSize(hTheme, hDC, iPartId, iStateId, prc, eSize, psz);
}

static int WINAPI NewSoftModalMessageBox(void* p)
{
    const auto ptc = TcCurrent();
    if (!ptc)
        return s_pfnSoftModalMessageBox(p);
    CMessageBoxHook Mb{};
    TcPreCreateWindow(&Mb);
    const auto r = s_pfnSoftModalMessageBox(p);
    TcPostCreateWindow();
    return r;
}

void UxfInitialize() noexcept
{
    SetPreferredAppMode(PreferredAppMode::AllowDark);
    RefreshImmersiveColorStuff();
    FlushMenuTheme();
    DetourTransactionBegin();
    s_pfnOpenNcThemeData = pfnOpenNcThemeData;
    DetourAttach(&s_pfnOpenNcThemeData, NewOpenNcThemeData);
    DetourAttach(&s_pfnOpenThemeData, NewOpenThemeData);
    DetourAttach(&s_pfnDrawThemeText, NewDrawThemeText);
    DetourAttach(&s_pfnDrawThemeTextEx, NewDrawThemeTextEx);
    const HMODULE hModUx = GetModuleHandleW(L"UxTheme.dll");
    EckAssert(hModUx);
    if ((s_pfnOpenThemeDataForDpi = (FOpenThemeDataForDpi)
        GetProcAddress(hModUx, "OpenThemeDataForDpi")))
        DetourAttach(&s_pfnOpenThemeDataForDpi, NewOpenThemeDataForDpi);
    DetourAttach(&s_pfnDrawThemeBackgroundEx, NewDrawThemeBackgroundEx);
    DetourAttach(&s_pfnDrawThemeBackground, NewDrawThemeBackground);
    DetourAttach(&s_pfnGetThemeColor, NewGetThemeColor);
    DetourAttach(&s_pfnCloseThemeData, NewCloseThemeData);
    DetourAttach(&s_pfnDrawThemeParentBackground, NewDrawThemeParentBackground);
    DetourAttach(&s_pfnGetThemePartSize, NewGetThemePartSize);
    const HMODULE hModUser32 = GetModuleHandleW(L"user32.dll");
    EckAssert(hModUser32);
    s_pfnSoftModalMessageBox = (FSoftModalMessageBox)
        GetProcAddress(hModUser32, "SoftModalMessageBox");
    if (s_pfnSoftModalMessageBox)
        DetourAttach(&s_pfnSoftModalMessageBox, NewSoftModalMessageBox);
    DetourTransactionCommit();
}
#endif// !ECK_OPT_NO_DARKMODE
ECK_NAMESPACE_END