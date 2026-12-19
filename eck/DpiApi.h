#pragma once
#include "ECK.h"

ECK_NAMESPACE_BEGIN
EckInline bool DaAdjustWindowRectEx(_Inout_ RECT* prc, DWORD dwStyle, bool bMenu,
    DWORD dwExStyle, [[maybe_unused]] UINT uDpi) noexcept
{
#if ECK_OPT_DYN_NF
    if (g_pfnAdjustWindowRectExForDpi)
        return g_pfnAdjustWindowRectExForDpi(prc, dwStyle, bMenu, dwExStyle, uDpi);
    else
        return AdjustWindowRectEx(prc, dwStyle, bMenu, dwExStyle);
#else
#if ECK_OPT_DPIAPI
    return AdjustWindowRectExForDpi(prc, dwStyle, bMenu, dwExStyle, uDpi);
#else
    return AdjustWindowRectEx(prc, dwStyle, bMenu, dwExStyle);
#endif// ECK_OPT_DPIAPI
#endif// ECK_OPT_DYN_NF
}

EckInline bool DaSystemParametersInfo(UINT uAction, UINT uParam, PVOID pParam,
    UINT fWinIni, [[maybe_unused]] UINT uDpi) noexcept
{
#if ECK_OPT_DYN_NF
    if (g_pfnSystemParametersInfoForDpi)
        return g_pfnSystemParametersInfoForDpi(uAction, uParam, pParam, fWinIni, uDpi);
    else
        return SystemParametersInfoW(uAction, uParam, pParam, fWinIni);
#else
#if ECK_OPT_DPIAPI
    return SystemParametersInfoForDpi(uAction, uParam, pParam, fWinIni, uDpi);
#else
    return SystemParametersInfoW(uAction, uParam, pParam, fWinIni);
#endif// ECK_OPT_DPIAPI
#endif// ECK_OPT_DYN_NF
}

EckInline int DaGetSystemMetrics(int nIndex, [[maybe_unused]] UINT uDpi) noexcept
{
#if ECK_OPT_DYN_NF
    if (g_pfnGetSystemMetricsForDpi)
        return g_pfnGetSystemMetricsForDpi(nIndex, uDpi);
    else
        return GetSystemMetrics(nIndex);
#else
#if ECK_OPT_DPIAPI
    return GetSystemMetricsForDpi(nIndex, uDpi);
#else
    return GetSystemMetrics(nIndex);
#endif// ECK_OPT_DPIAPI
#endif// ECK_OPT_DYN_NF
}
ECK_NAMESPACE_END