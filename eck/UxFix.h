#pragma once
#include "CWindow.h"

ECK_NAMESPACE_BEGIN
#if ECK_OPT_NO_DARKMODE
EckInlineCe HRESULT UxfMenuInitialize(CWindow* pWnd) noexcept
{
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}
EckInlineCe HRESULT UxfMenuUninitialize(CWindow* pWnd) noexcept
{
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}
#else
HRESULT UxfMenuInitialize(CWindow* pWnd) noexcept;
HRESULT UxfMenuUninitialize(CWindow* pWnd) noexcept;
#endif// ECK_OPT_NO_DARKMODE
ECK_NAMESPACE_END