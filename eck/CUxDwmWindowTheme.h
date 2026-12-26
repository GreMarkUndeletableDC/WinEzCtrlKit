#pragma once
#include "NativeWrapper.h"
#include "StringUtility.h"

#include <vssym32.h>

ECK_NAMESPACE_BEGIN
enum DWMWINDOWPART
{
#pragma region 亮色
    // 按钮背景
    BUTTONACTIVECAPTION = 3,
    BUTTONINACTIVECAPTION,

    BUTTONACTIVECAPTIONEND,
    BUTTONINACTIVECAPTIONEND,

    BUTTONACTIVECLOSE,
    BUTTONINACTIVECLOSE,
    BUTTONACTIVECLOSEALONE,
    BUTTONINACTIVECLOSEALONE,
    // 按钮图标
    DWMWB_LIGHTBEGIN = 11,
    BUTTONCLOSEGLYPH96 = 11,
    BUTTONCLOSEGLYPH120,
    BUTTONCLOSEGLYPH144,
    BUTTONCLOSEGLYPH192,

    BUTTONHELPGLYPH96,
    BUTTONHELPGLYPH120,
    BUTTONHELPGLYPH144,
    BUTTONHELPGLYPH192,

    BUTTONMAXGLYPH96,
    BUTTONMAXGLYPH120,
    BUTTONMAXGLYPH144,
    BUTTONMAXGLYPH192,

    BUTTONMINGLYPH96,
    BUTTONMINGLYPH120,
    BUTTONMINGLYPH144,
    BUTTONMINGLYPH192,

    BUTTONRESTOREGLYPH96,
    BUTTONRESTOREGLYPH120,
    BUTTONRESTOREGLYPH144,
    BUTTONRESTOREGLYPH192,
#pragma endregion 亮色
#pragma region 暗色
    // 按钮背景
    BUTTONACTIVECAPTIONDARK = 88,
    BUTTONINACTIVECAPTIONDARK,

    BUTTONACTIVECAPTIONENDDARK,
    BUTTONINACTIVECAPTIONENDDARK,
    // 按钮图标
    DWMWB_DARKBEGIN = 64,
    BUTTONCLOSEGLYPH96DARK = 64,
    BUTTONCLOSEGLYPH120DARK,
    BUTTONCLOSEGLYPH144DARK,
    BUTTONCLOSEGLYPH192DARK,

    BUTTONHELPGLYPH96DARK,
    BUTTONHELPGLYPH120DARK,
    BUTTONHELPGLYPH144DARK,
    BUTTONHELPGLYPH192DARK,

    BUTTONMAXGLYPH96DARK,
    BUTTONMAXGLYPH120DARK,
    BUTTONMAXGLYPH144DARK,
    BUTTONMAXGLYPH192DARK,

    BUTTONMINGLYPH96DARK,
    BUTTONMINGLYPH120DARK,
    BUTTONMINGLYPH144DARK,
    BUTTONMINGLYPH192DARK,

    BUTTONRESTOREGLYPH96DARK,
    BUTTONRESTOREGLYPH120DARK,
    BUTTONRESTOREGLYPH144DARK,
    BUTTONRESTOREGLYPH192DARK,
#pragma endregion 暗色
};

// TMT_CONTENTMARGINS
struct UDW_PART
{
    RECT rcInAtlas;
    MARGINS mgContent;
    int cSubImage;
};

struct UDW_EXTRA
{
    int idxGlyph;
    int idxBack;
};

// 不能更改常量值
enum class UdwPart : BYTE
{
    Close,
    Help,
    Maximize,
    Minimize,
    Restore,

    Invalid,// 用于命中测试
    Space   // 用于命中测试
};

// 不能更改常量值
enum class UdwState : BYTE
{
    Normal,
    Hot,
    Pressed,
    Disabled
};

class CUxDwmWindowTheme
{
public:
    constexpr static size_t PartCount = 92;
private:
    UDW_PART m_vItem[PartCount]{};
    HTHEME m_hTheme{};
    HINSTANCE m_hInstStyle{};

    void QueryAtlasInformation(size_t idxPart, _Out_ UDW_PART& Info) noexcept
    {
        const auto i = (int)idxPart;
        GetThemeRect(m_hTheme, i, 0, TMT_ATLASRECT, &Info.rcInAtlas);
        GetThemeMargins(m_hTheme, nullptr, i, 0,
            TMT_CONTENTMARGINS, nullptr, &Info.mgContent);
        GetThemeInt(m_hTheme, i, 0, TMT_IMAGECOUNT, &Info.cSubImage);
    }

    void ClipPartRect(size_t idxPart, UdwState eState, _Out_ RECT& rc) const noexcept
    {
        const auto& e = m_vItem[idxPart];

        const int cSub = std::max(1, e.cSubImage);
        const int cyStrip = e.rcInAtlas.bottom - e.rcInAtlas.top;
        const int y = e.rcInAtlas.top + cyStrip * (int)eState / cSub;
        const int cy = e.rcInAtlas.top + cyStrip * ((int)eState + 1) / cSub - y;

        rc.left = e.rcInAtlas.left + 1;
        rc.right = e.rcInAtlas.right - 1;
        rc.top = y + 1;
        rc.bottom = y + cy - 1;
    }
public:
    ECK_DISABLE_COPY_MOVE_DEF_CONS(CUxDwmWindowTheme);

    ~CUxDwmWindowTheme() noexcept { Clear(); }

    void Clear() noexcept
    {
        if (m_hTheme)
        {
            CloseThemeData(m_hTheme);
            m_hTheme = nullptr;
        }
        if (m_hInstStyle)
        {
            FreeLibrary(m_hInstStyle);
            m_hInstStyle = nullptr;
        }
        ZeroMemory(m_vItem, sizeof(m_vItem));
    }

    bool LoadDefaultTheme() noexcept
    {
        Clear();
        constexpr WCHAR ThemeFile[]{ LR"(\Resources\Themes\aero\aero.msstyles)" };
        const auto pszWinDir = NaGetNtSystemRoot();
        const size_t cchWinDir = TcsLength(pszWinDir);

        const size_t cchBuf = cchWinDir + ARRAYSIZE(ThemeFile);
#pragma warning(suppress:6255)
        const auto pszBuf = (PWSTR)_alloca(cchBuf * sizeof(WCHAR));
        TcsCopyLength(pszBuf, pszWinDir, cchWinDir);
        TcsCopyLength(pszBuf + cchWinDir, ThemeFile, ARRAYSIZE(ThemeFile));

        m_hInstStyle = LoadLibraryExW(pszBuf, 0, LOAD_LIBRARY_AS_DATAFILE);
        if (!m_hInstStyle)
            return false;
        m_hTheme = OpenThemeData(nullptr, L"DWMWINDOW");
        if (!m_hTheme)
        {
            FreeLibrary(m_hInstStyle);
            m_hInstStyle = nullptr;
            return false;
        }

        EckCounter(PartCount, i)
            QueryAtlasInformation(i, m_vItem[i]);
        return true;
    }

    std::span<const BYTE> GetAtlasImageData(
        _Out_opt_ HRESULT* phr = nullptr) const noexcept
    {
        void* p{};
        DWORD cb{};
        const auto hr = GetThemeStream(m_hTheme, 0, 0,
            TMT_DISKSTREAM, &p, &cb, m_hInstStyle);
        if (phr)
            *phr = hr;
        return { (PCBYTE)p, cb };
    }

    /// <summary>
    /// 取部件矩形
    /// </summary>
    /// <param name="rc">结果矩形</param>
    /// <param name="rcBack">结果背景矩形</param>
    /// <param name="ePart">部件类别</param>
    /// <param name="eState">部件状态</param>
    /// <param name="bDark">是否暗色</param>
    /// <param name="bActive">标题栏是否激活</param>
    /// <param name="bCloseAlone">应显示的控制按钮组中仅有关闭按钮</param>
    /// <param name="iDpi">DPI，将向上舍入到最近的DPI</param>
    /// <param name="pExtra">可选返回部件索引</param>
    /// <returns>成功返回TRUE，失败返回FALSE</returns>
    bool GetPartRect(
        _Out_ RECT& rc,
        _Out_ RECT& rcBack,
        UdwPart ePart,
        UdwState eState,
        bool bDark,
        bool bActive,
        bool bCloseAlone,
        int iDpi,
        _Out_opt_ UDW_EXTRA* pExtra = nullptr) const noexcept
    {
        if (// 暗色模式需要1809+
            (g_NtVersion.uBuild < WINVER_1809 && bDark) ||
            // 暂不支持Win7及以下版本
            (g_NtVersion.uMajor < 6) ||
            (g_NtVersion.uMajor == 6 && g_NtVersion.uMinor < 2))
        {
            rc = rcBack = {};
            if (pExtra) *pExtra = {};
            return false;
        }

        int idxDpiVer;
        if (iDpi > 144)
            idxDpiVer = 3;
        else if (iDpi > 120)
            idxDpiVer = 2;
        else if (iDpi > 96)
            idxDpiVer = 1;
        else
            idxDpiVer = 0;

        const auto bNt6_23 = (g_NtVersion.uMajor == 6 &&
            (g_NtVersion.uMinor == 2 || g_NtVersion.uMinor == 3));

        const int idxGlyph =
            (bDark ? DWMWB_DARKBEGIN : DWMWB_LIGHTBEGIN) +
            (int)ePart * 4 +
            idxDpiVer +
            (bNt6_23 ? 1 : 0);
        ClipPartRect(idxGlyph, eState, rc);

        int idxBack;
        if (ePart == UdwPart::Close)
        {
            if (bCloseAlone)
                idxBack = bActive ? BUTTONACTIVECLOSEALONE : BUTTONINACTIVECLOSEALONE;
            else
                idxBack = bActive ? BUTTONACTIVECLOSE : BUTTONINACTIVECLOSE;
        }
        else if (ePart == UdwPart::Minimize)
        {
            if (bDark)
                idxBack = bActive ? BUTTONACTIVECAPTIONENDDARK : BUTTONINACTIVECAPTIONENDDARK;
            else
                idxBack = bActive ? BUTTONACTIVECAPTIONEND : BUTTONINACTIVECAPTIONEND;
        }
        else
        {
            if (bDark)
                idxBack = bActive ? BUTTONACTIVECAPTIONDARK : BUTTONINACTIVECAPTIONDARK;
            else
                idxBack = bActive ? BUTTONACTIVECAPTION : BUTTONINACTIVECAPTION;
        }
        ClipPartRect(idxBack, eState, rcBack);

        if (pExtra)
        {
            pExtra->idxGlyph = idxGlyph;
            pExtra->idxBack = idxBack;
        }
        return true;
    }

    EckInlineNdCe auto& AtPart(int idx) const noexcept { return m_vItem[idx]; }

    EckInlineNdCe HTHEME GetThemeHandle() const noexcept { return m_hTheme; }
};
ECK_NAMESPACE_END