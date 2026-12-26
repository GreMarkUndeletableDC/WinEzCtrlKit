#pragma once
#include "ECK.h"

ECK_NAMESPACE_BEGIN
inline constexpr CHAR SpaceCharsA[]{ " \t\r\n" };
inline constexpr WCHAR SpaceCharsW[]{ L" \t\r\n" };
// U+00A0 non-breaking space
// U+2000-2006 EN space
// U+2007 figure space
// U+2008 punctuation space
// U+2009 thin space
// U+200A hair space
// U+200B zero width space
// U+202F narrow no-break space
// U+205F medium mathematical space
// U+3000 ideographic space
// U+FEFF zero width no-break space
inline constexpr WCHAR SpaceCharsFullW[]{ L" \t\r\n\u00A0\u2000\u2001\u2002\u2003\u2004\u2005\u2006\u2007\u2008\u2009\u200A\u200B\u202F\u205F\u3000\uFEFF" };

template<CcpChar TChar>
EckInlineNd TChar TchToUpper(TChar c) noexcept
{
    if constexpr (std::is_same_v<TChar, char>)
        return (TChar)__ascii_toupper(c);
    else
        return (TChar)__ascii_towupper(c);
}
template<CcpChar TChar>
EckInlineNd TChar TchToLower(TChar c) noexcept
{
    if constexpr (std::is_same_v<TChar, char>)
        return (TChar)__ascii_tolower(c);
    else
        return (TChar)__ascii_towlower(c);
}

template<CcpChar TChar>
EckInlineNdCe bool TchIsAlpha(TChar c) noexcept
{
    if constexpr (std::is_same_v<TChar, char>)
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
    else
        return __ascii_iswalpha(c);
}
template<CcpChar TChar>
EckInlineNdCe bool TchIsDigit(TChar c) noexcept
{
    if constexpr (std::is_same_v<TChar, char>)
        return c >= '0' && c <= '9';
    else
        return __ascii_iswdigit(c);
}
template<CcpChar TChar>
EckInlineNdCe bool TchIsAlphaDigit(TChar c) noexcept
{
    return TchIsAlpha(c) || TchIsDigit(c);
}

template<CcpChar TChar>
EckInlineNdCe bool TchEqual(TChar c1, TChar c2) noexcept
{
    return c1 == c2;
}
template<CcpChar TChar>
EckInlineNd bool TchEqualI(TChar c1, TChar c2) noexcept
{
    return TchToUpper(c1) == TchToUpper(c2);
}

template<CcpCharPointer TPtr>
EckInlineNd size_t TcsLength(_In_z_ TPtr Str) noexcept
{
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return strlen(Str);
    else
        return wcslen(Str);
}
template<CcpCharPointer TPtr>
EckInlineNd size_t TcsLengthSafe(_In_reads_or_z_(Max) TPtr Str, size_t Max) noexcept
{
    size_t c{};
    const auto pEnd = Str + Max;
    for (auto p = Str; p < pEnd && *p; ++p, ++c);
    return c;
}

template<CcpCharPointer TPtr>
EckInlineNd bool TcsEqual(_In_z_ TPtr Str1, _In_z_ ConstCharPointer_T<TPtr> Str2) noexcept
{
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return strcmp(Str1, Str2) == 0;
    else
        return wcscmp(Str1, Str2) == 0;
}
template<CcpCharPointer TPtr>
EckInlineNd bool TcsEqualI(_In_z_ TPtr Str1, _In_z_ ConstCharPointer_T<TPtr> Str2) noexcept
{
    for (;; ++Str1, ++Str2)
    {
        if (!TchEqualI(*Str1, *Str2))
            return false;
        if (!*Str1)
            return true;
    }
}

template<CcpCharPointer TPtr>
EckInlineNd bool TcsEqualMaxLength(
    _In_reads_or_z_(Max) TPtr Str1,
    _In_reads_or_z_(Max) ConstCharPointer_T<TPtr> Str2,
    size_t Max) noexcept
{
    if (!Max)
        return true;
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return strncmp(Str1, Str2, Max) == 0;
    else
        return wcsncmp(Str1, Str2, Max) == 0;
}
template<CcpCharPointer TPtr>
EckInlineNd bool TcsEqualMaxLengthI(
    _In_reads_or_z_(Max) TPtr Str1,
    _In_reads_or_z_(Max) ConstCharPointer_T<TPtr> Str2,
    size_t Max) noexcept
{
    for (size_t i = 0; i < Max; ++i)
    {
        if (!TchEqualI(Str1[i], Str2[i]))
            return false;
        if (!Str1[i])
            return true;
    }
    return true;
}

template<CcpCharPointer TPtr>
EckInlineNd bool TcsEqualLength(
    _In_reads_(Len) TPtr Str1,
    _In_reads_(Len) ConstCharPointer_T<TPtr> Str2,
    size_t Len) noexcept
{
    if (!Len)
        return true;
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return memcmp(Str1, Str2, Len) == 0;
    else
        return wmemcmp(Str1, Str2, Len) == 0;
}
template<CcpCharPointer TPtr>
EckInlineNd bool TcsEqualLengthI(
    _In_reads_(Len) TPtr Str1,
    _In_reads_(Len) ConstCharPointer_T<TPtr> Str2,
    size_t Len) noexcept
{
    EckCounter(Len, i)
    {
        if (!TchEqualI(Str1[i], Str2[i]))
            return false;
    }
    return true;
}

template<CcpCharPointer TPtr>
EckInlineNd bool TcsEqualLength2(
    _In_reads_(Len1) TPtr Str1,
    size_t Len1,
    _In_reads_(Len2) ConstCharPointer_T<TPtr> Str2,
    size_t Len2) noexcept
{
    if (Len1 != Len2)
        return false;
    return TcsEqualLength(Str1, Str2, Len1);
}
template<CcpCharPointer TPtr>
EckInlineNd bool TcsEqualLength2I(
    _In_reads_(Len1) TPtr Str1,
    size_t Len1,
    _In_reads_(Len2) ConstCharPointer_T<TPtr> Str2,
    size_t Len2) noexcept
{
    if (Len1 != Len2)
        return false;
    return TcsEqualLengthI(Str1, Str2, Len1);
}

template<CcpCharPointer TPtr>
EckInlineNd bool TcsIsStartWithLength2(
    _In_reads_(Len1) TPtr Str1,
    size_t Len1,
    _In_reads_(Len2) ConstCharPointer_T<TPtr> Str2,
    size_t Len2) noexcept
{
    if (Len1 < Len2)
        return false;
    return TcsEqualLength(Str1, Str2, Len2);
}
template<CcpCharPointer TPtr>
EckInlineNd bool TcsIsStartWithLength2I(
    _In_reads_(Len1) TPtr Str1,
    size_t Len1,
    _In_reads_(Len2) ConstCharPointer_T<TPtr> Str2,
    size_t Len2) noexcept
{
    if (Len1 < Len2)
        return false;
    return TcsEqualLengthI(Str1, Str2, Len2);
}

template<CcpCharPointer TPtr>
EckInlineNd bool TcsIsEndWithLength2(
    _In_reads_(Len1) TPtr Str1,
    size_t Len1,
    _In_reads_(Len2) ConstCharPointer_T<TPtr> Str2,
    size_t Len2) noexcept
{
    if (Len1 < Len2)
        return false;
    if (!Len2)
        return true;
    return TcsEqualLength(Str1 + Len1 - Len2, Str2, Len2);
}
template<CcpCharPointer TPtr>
EckInlineNd bool TcsIsEndWithLength2I(
    _In_reads_(Len1) TPtr Str1,
    size_t Len1,
    _In_reads_(Len2) ConstCharPointer_T<TPtr> Str2,
    size_t Len2) noexcept
{
    if (Len1 < Len2)
        return false;
    if (!Len2)
        return true;
    return TcsEqualLengthI(Str1 + Len1 - Len2, Str2, Len2);
}

template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsChar(_In_z_ TPtr Str, CharFromPointer_T<TPtr> c) noexcept
{
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return (TPtr)strchr((CHAR*)Str, (CHAR)c);
    else
        return (TPtr)wcschr((WCHAR*)Str, (WCHAR)c);
}
template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsCharLength(
    _In_reads_(Len) TPtr Str,
    size_t Len,
    CharFromPointer_T<TPtr> c) noexcept
{
    if (!Len)
        return nullptr;
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return (TPtr)memchr((CHAR*)Str, (CHAR)c, Len);
    else
        return (TPtr)wmemchr((WCHAR*)Str, (WCHAR)c, Len);
}
template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsCharLengthI(
    _In_reads_(Len) TPtr Str,
    size_t Len,
    CharFromPointer_T<TPtr> c) noexcept
{
    const auto pEnd = Str + Len;
    for (; Str < pEnd; ++Str)
    {
        if (TchEqualI(*Str, c))
            return Str;
    }
    return nullptr;
}

template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsRChar(_In_z_ TPtr Str, CharFromPointer_T<TPtr> c) noexcept
{
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return (TPtr)strrchr((CHAR*)Str, (CHAR)c);
    else
        return (TPtr)wcsrchr((WCHAR*)Str, (WCHAR)c);
}
template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsRCharLength(
    _In_reads_(Len) TPtr Str,
    size_t Len,
    CharFromPointer_T<TPtr> c) noexcept
{
    if (!Len)
        return nullptr;
    for (auto p = Str + Len - 1; p >= Str; --p)
    {
        if (*p == c)
            return p;
    }
    return nullptr;
}
template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsRCharLengthI(
    _In_reads_(Len) TPtr Str,
    size_t Len,
    CharFromPointer_T<TPtr> c) noexcept
{
    if (!Len)
        return nullptr;
    for (auto p = Str + Len - 1; p >= Str; --p)
    {
        if (TchEqualI(*p, c))
            return p;
    }
    return nullptr;
}

template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsString(_In_z_ TPtr Str, _In_z_ ConstCharPointer_T<TPtr> SubStr) noexcept
{
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return (TPtr)strstr((CHAR*)Str, SubStr);
    else
        return (TPtr)wcsstr((WCHAR*)Str, SubStr);
}
template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsStringI(_In_z_ TPtr Str, _In_z_ ConstCharPointer_T<TPtr> SubStr) noexcept
{
    if (!*SubStr)
        return Str;
    for (; *Str; ++Str)
    {
        if (TchEqualI(*Str, *SubStr))
        {
            for (auto p1 = Str, p2 = SubStr; *p2; ++p1, ++p2)
            {
                if (!*p1 || !TchEqualI(*p1, *p2))
                    goto Next;
            }
            return Str;
        }
    Next:;
    }
    return nullptr;
}

template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsStringLength(
    _In_reads_(Len) TPtr Str,
    size_t Len,
    _In_reads_(SubLen) ConstCharPointer_T<TPtr> SubStr,
    size_t SubLen) noexcept
{
    if (Len < SubLen)
        return nullptr;
    if (SubLen == 0 || *SubStr == '\0')
        return Str;
    const auto pEnd = Str + Len - SubLen + 1;
    for (auto p = Str; p < pEnd; ++p)
    {
        const auto pFind = TcsCharLength(p, pEnd - p, *SubStr);
        if (!pFind)
            return nullptr;
        if (TcsEqualLength(pFind, SubStr, SubLen))
            return pFind;
        p = pFind;
    }
    return nullptr;
}
template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsStringLengthI(
    _In_reads_(Len) TPtr Str,
    size_t Len,
    _In_reads_(SubLen) ConstCharPointer_T<TPtr> SubStr,
    size_t SubLen) noexcept
{
    if (Len < SubLen)
        return nullptr;
    if (SubLen == 0 || *SubStr == '\0')
        return Str;
    for (auto p = Str; p < Str + Len - SubLen + 1; ++p)
    {
        if (TchEqualI(*p, *SubStr) && TcsEqualLengthI(p, SubStr, SubLen))
            return p;
    }
    return nullptr;
}

template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsRStringLength(
    _In_reads_(Len) TPtr Str,
    size_t Len,
    _In_reads_(SubLen) ConstCharPointer_T<TPtr> SubStr,
    size_t SubLen,
    size_t posStart = SIZE_MAX) noexcept
{
    if (Len < SubLen)
        return nullptr;
    if (SubLen == 0 || *SubStr == '\0')
        return Str + std::min(posStart, Len - SubLen);
    for (auto p = Str + std::min(posStart, Len - SubLen); p >= Str; --p)
    {
        if (TchEqual(*p, *SubStr) && TcsEqualLength(p, SubStr, SubLen))
            return p;
    }
    return nullptr;
}
template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsRStringLengthI(
    _In_reads_(Len) TPtr Str,
    size_t Len,
    _In_reads_(SubLen) ConstCharPointer_T<TPtr> SubStr,
    size_t SubLen,
    size_t posStart = SIZE_MAX) noexcept
{
    if (Len < SubLen)
        return nullptr;
    if (SubLen == 0 || *SubStr == '\0')
        return Str + std::min(posStart, Len - SubLen);
    for (auto p = Str + std::min(posStart, Len - SubLen); p >= Str; --p)
    {
        if (TchEqualI(*p, *SubStr) && TcsEqualLengthI(p, SubStr, SubLen))
            return p;
    }
    return nullptr;
}

template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsCharFirstOf(
    _In_reads_(Len) TPtr Str,
    size_t Len,
    _In_reads_(CharsLen) ConstCharPointer_T<TPtr> Chars,
    size_t CharsLen) noexcept
{
    for (auto p = Str; p < Str + Len; ++p)
    {
        if (TcsCharLength(Chars, CharsLen, *p))
            return p;
    }
    return nullptr;
}
template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsCharFirstNotOf(
    _In_reads_(Len) TPtr Str,
    size_t Len,
    _In_reads_(CharsLen) ConstCharPointer_T<TPtr> Chars,
    size_t CharsLen) noexcept
{
    for (auto p = Str; p < Str + Len; ++p)
    {
        if (!TcsCharLength(Chars, CharsLen, *p))
            return p;
    }
    return nullptr;
}
template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsCharLastOf(
    _In_reads_(Len) TPtr Str,
    size_t Len,
    _In_reads_(CharsLen) ConstCharPointer_T<TPtr> Chars,
    size_t CharsLen,
    size_t posStart = SIZE_MAX) noexcept
{
    if (!Len)
        return nullptr;
    for (auto p = Str + std::min(posStart, Len - 1); p >= Str; --p)
    {
        if (TcsCharLength(Chars, CharsLen, *p))
            return p;
    }
    return nullptr;
}
template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsCharLastNotOf(
    _In_reads_(Len) TPtr Str,
    size_t Len,
    _In_reads_(CharsLen) ConstCharPointer_T<TPtr> Chars,
    size_t CharsLen,
    size_t posStart = SIZE_MAX) noexcept
{
    if (!Len)
        return nullptr;
    for (auto p = Str + std::min(posStart, Len - 1); p >= Str; --p)
    {
        if (!TcsCharLength(Chars, CharsLen, *p))
            return p;
    }
    return nullptr;
}

template<CcpCharPointer TPtr>
_Ret_maybenull_ EckInlineNd TPtr TcsCharFirstOf(_In_z_ TPtr Str, _In_z_ ConstCharPointer_T<TPtr> Chars) noexcept
{
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return (TPtr)strpbrk(Str, Chars);
    else
        return (TPtr)wcspbrk(Str, Chars);
}

template<CcpNonConstCharPointer TPtr>
_Post_equal_to_(Dst) EckInline TPtr TcsCopy(
    _Out_writes_z_(_String_length_(Src) + 1) TPtr Dst,
    _In_z_ ConstCharPointer_T<TPtr> Src) noexcept
{
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return strcpy(Dst, Src);
    else
        return wcscpy(Dst, Src);
}
template<CcpNonConstCharPointer TPtr>
_Post_equal_to_(Dst) EckInline TPtr TcsCopyLength(
    _Out_writes_all_(Len) TPtr Dst,
    _In_reads_(Len) ConstCharPointer_T<TPtr> Src,
    size_t Len) noexcept
{
    if (!Len)
        return Dst;
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return (TPtr)memcpy(Dst, Src, Len);
    else
        return (TPtr)wmemcpy(Dst, Src, Len);
}
template<CcpNonConstCharPointer TPtr>
_Post_equal_to_(Dst) EckInline TPtr TcsCopyLengthEnd(
    _Out_writes_all_(Len + 1) TPtr Dst,
    _In_reads_(Len) ConstCharPointer_T<TPtr> Src,
    size_t Len) noexcept
{
    *(TcsCopyLength(Dst, Src, Len) + Len) = 0;
    return Dst;
}

template<CcpNonConstCharPointer TPtr>
_Post_equal_to_(Dst) EckInline TPtr TcsMoveLength(
    _Out_writes_all_(Len) TPtr Dst,
    _In_reads_(Len) ConstCharPointer_T<TPtr> Src,
    size_t Len) noexcept
{
    if (!Len)
        return Dst;
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return (TPtr)memmove(Dst, Src, Len);
    else
        return (TPtr)wmemmove(Dst, Src, Len);
}
template<CcpNonConstCharPointer TPtr>
_Post_equal_to_(Dst) EckInline TPtr TcsMoveLengthEnd(
    _Out_writes_all_(Len + 1) TPtr Dst,
    _In_reads_(Len) ConstCharPointer_T<TPtr> Src,
    size_t Len) noexcept
{
    *(TcsMoveLength(Dst, Src, Len) + Len) = 0;
    return Dst;
}

template<CcpCharPointer TPtr>
EckInlineNd int TcsCompare(_In_z_ TPtr Str1, _In_z_ ConstCharPointer_T<TPtr> Str2) noexcept
{
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return strcmp(Str1, Str2);
    else
        return wcscmp(Str1, Str2);
}
template<CcpCharPointer TPtr>
EckInlineNd int TcsCompareMaxLength(
    _In_reads_or_z_(Max) TPtr Str1,
    _In_reads_or_z_(Max) ConstCharPointer_T<TPtr> Str2,
    size_t Max) noexcept
{
    if (!Max)
        return 0;
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return strncmp(Str1, Str2, Max);
    else
        return wcsncmp(Str1, Str2, Max);
}
template<CcpCharPointer TPtr>
EckInlineNd int TcsCompareLength(
    _In_reads_(Len) TPtr Str1,
    _In_reads_(Len) ConstCharPointer_T<TPtr> Str2,
    size_t Len) noexcept
{
    if (!Len)
        return 0;
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return memcmp(Str1, Str2, Len);
    else
        return wmemcmp(Str1, Str2, Len);
}
template<CcpCharPointer TPtr>
EckInlineNd int TcsCompareLength2(
    _In_reads_(Len1) TPtr Str1,
    size_t Len1,
    _In_reads_(Len2) ConstCharPointer_T<TPtr> Str2,
    size_t Len2) noexcept
{
    const auto r = TcsCompareLength(Str1, Str2, std::min(Len1, Len2));
    if (r)
        return r;
    if (Len1 < Len2)
        return -1;
    if (Len1 > Len2)
        return 1;
    return 0;
}

template<CcpCharPointer TPtr>
EckInlineNd int TcsCompareI(_In_z_ TPtr Str1, _In_z_ ConstCharPointer_T<TPtr> Str2) noexcept
{
    using TChar = CharFromPointer_T<TPtr>;
    for (;; ++Str1, ++Str2)
    {
        const auto ch1 = (std::make_signed_t<TChar>)TchToLower(*Str1);
        const auto ch2 = (std::make_signed_t<TChar>)TchToLower(*Str2);
        if (ch1 != ch2)
            return ch1 - ch2;
        if (!ch1)
            return 0;
    }
}
template<CcpCharPointer TPtr>
EckInlineNd int TcsCompareMaxLengthI(
    _In_reads_or_z_(Max) TPtr Str1,
    _In_reads_or_z_(Max) ConstCharPointer_T<TPtr> Str2,
    size_t Max) noexcept
{
    using TChar = CharFromPointer_T<TPtr>;
    for (size_t i = 0; i < Max; ++i)
    {
        const auto ch1 = (std::make_signed_t<TChar>)TchToLower(Str1[i]);
        const auto ch2 = (std::make_signed_t<TChar>)TchToLower(Str2[i]);
        if (ch1 != ch2)
            return ch1 - ch2;
        if (!ch1)
            return 0;
    }
    return 0;
}
template<CcpCharPointer TPtr>
EckInlineNd int TcsCompareLengthI(
    _In_reads_(Len) TPtr Str1,
    _In_reads_(Len) ConstCharPointer_T<TPtr> Str2,
    size_t Len) noexcept
{
    using TChar = CharFromPointer_T<TPtr>;
    const auto pEnd1 = Str1 + Len;
    for (auto p1 = Str1, p2 = Str2; p1 < pEnd1; ++p1, ++p2)
    {
        const auto ch1 = (std::make_signed_t<TChar>)TchToLower(*p1);
        const auto ch2 = (std::make_signed_t<TChar>)TchToLower(*p2);
        if (ch1 != ch2)
            return ch1 - ch2;
    }
    return 0;
}
template<CcpCharPointer TPtr>
EckInlineNd int TcsCompareLength2I(
    _In_reads_(Len1) TPtr Str1,
    size_t Len1,
    _In_reads_(Len2) ConstCharPointer_T<TPtr> Str2,
    size_t Len2) noexcept
{
    const auto r = TcsCompareLengthI(Str1, Str2, std::min(Len1, Len2));
    if (r)
        return r;
    if (Len1 < Len2)
        return -1;
    if (Len1 > Len2)
        return 1;
    return 0;
}

template<CcpNonConstCharPointer TPtr>
EckInline TPtr TcsSet(
    _Out_writes_all_(cchDst) TPtr Dst,
    CharFromPointer_T<TPtr> ch,
    size_t cchDst) noexcept
{
    if (!cchDst)
        return Dst;
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        return (TPtr)memset(Dst, ch, cchDst);
    else
        return (TPtr)wmemset(Dst, ch, cchDst);
}


template<CcpCharPointer TPtr>
EckInlineNd int FindString(
    _In_z_ TPtr pszText,
    _In_z_ ConstCharPointer_T<TPtr> pszSub,
    int posStart = 0) noexcept
{
    const auto pszFind = TcsString(pszText + posStart, pszSub);
    return pszFind ? int(pszFind - pszText) : -1;
}
template<CcpCharPointer TPtr>
EckInlineNd int FindStringI(
    _In_z_ TPtr pszText,
    _In_z_ ConstCharPointer_T<TPtr> pszSub,
    int posStart = 0) noexcept
{
    const auto pszFind = TcsStringI(pszText + posStart, pszSub);
    return pszFind ? int(pszFind - pszText) : -1;
}

template<CcpCharPointer TPtr>
EckInlineNd int FindStringLength(
    _In_reads_(cchText) TPtr pszText,
    int cchText,
    _In_reads_(cchSub) ConstCharPointer_T<TPtr> pszSub,
    int cchSub,
    int posStart = 0) noexcept
{
    if (posStart < 0 || posStart > cchText)
        return -1;
    const auto pFind = TcsStringLength(pszText + posStart, cchText - posStart, pszSub, cchSub);
    return pFind ? int(pFind - pszText) : -1;
}
template<CcpCharPointer TPtr>
EckInlineNd int FindStringLengthI(
    _In_reads_(cchText) TPtr pszText,
    int cchText,
    _In_reads_(cchSub) ConstCharPointer_T<TPtr> pszSub,
    int cchSub,
    int posStart = 0) noexcept
{
    if (posStart < 0 || posStart > cchText)
        return -1;
    const auto pFind = TcsStringLengthI(pszText + posStart, cchText - posStart, pszSub, cchSub);
    return pFind ? int(pFind - pszText) : -1;
}

template<CcpCharPointer TPtr>
EckInlineNd int RFindString(
    _In_reads_(cchText) TPtr pszText,
    int cchText,
    _In_reads_(cchSub) ConstCharPointer_T<TPtr> pszSub,
    int cchSub,
    int posStart = -1) noexcept
{
    const auto pFind = TcsRStringLength(pszText, cchText, pszSub, cchSub, posStart);
    return pFind ? int(pFind - pszText) : -1;
}
template<CcpCharPointer TPtr>
EckInlineNd int RFindStringI(
    _In_reads_(cchText) TPtr pszText,
    int cchText,
    _In_reads_(cchSub) ConstCharPointer_T<TPtr> pszSub,
    int cchSub,
    int posStart = -1) noexcept
{
    const auto pFind = TcsRStringLengthI(pszText, cchText, pszSub, cchSub, posStart);
    return pFind ? int(pFind - pszText) : -1;
}

template<CcpCharPointer TPtr>
EckInlineNd int FindChar(
    _In_z_ TPtr pszText,
    CharFromPointer_T<TPtr> ch,
    int posStart = 0) noexcept
{
    const auto pszFind = TcsChar(pszText + posStart, ch);
    return pszFind ? int(pszFind - pszText) : -1;
}
template<CcpCharPointer TPtr>
EckInlineNd int FindCharLength(
    _In_reads_(cchText) TPtr pszText,
    int cchText,
    CharFromPointer_T<TPtr> ch,
    int posStart = 0) noexcept
{
    EckAssert(posStart >= 0 && posStart <= cchText);
    const auto pFind = TcsCharLength(pszText + posStart, cchText - posStart, ch);
    return pFind ? int(pFind - pszText) : -1;
}
template<CcpCharPointer TPtr>
EckInlineNd int RFindCharLength(
    _In_reads_(cchText) TPtr pszText,
    int cchText,
    CharFromPointer_T<TPtr> ch,
    int posStart = -1) noexcept
{
    if (posStart < 0)
        posStart = cchText - 1;
    EckAssert(posStart >= 0 && posStart <= cchText);
    const auto pFind = TcsRCharLength(pszText, std::min(posStart + 1, cchText), ch);
    return pFind ? int(pFind - pszText) : -1;
}

template<CcpCharPointer TPtr>
EckInlineNd int FindCharFirstOf(
    _In_reads_(cchText) TPtr pszText,
    int cchText,
    _In_reads_(cchChars) ConstCharPointer_T<TPtr> pszChars,
    int cchChars,
    int posStart = 0) noexcept
{
    EckAssert(posStart >= 0 && posStart <= cchText);
    const auto pszFind = TcsCharFirstOf(pszText + posStart, cchText - posStart, pszChars, cchChars);
    return pszFind ? int(pszFind - pszText) : -1;
}
template<CcpCharPointer TPtr>
EckInlineNd int FindCharFirstNotOf(
    _In_reads_(cchText) TPtr pszText,
    int cchText,
    _In_reads_(cchChars) ConstCharPointer_T<TPtr> pszChars,
    int cchChars,
    int posStart = 0) noexcept
{
    const auto pszFind = TcsCharFirstNotOf(pszText + posStart, cchText - posStart, pszChars, cchChars);
    return pszFind ? int(pszFind - pszText) : -1;
}
template<CcpCharPointer TPtr>
EckInlineNd int FindCharLastOf(
    _In_reads_(cchText) TPtr pszText,
    int cchText,
    _In_reads_(cchChars) ConstCharPointer_T<TPtr> pszChars,
    int cchChars,
    int posStart = -1) noexcept
{
    const auto pszFind = TcsCharLastOf(pszText, cchText, pszChars, cchChars, posStart);
    return pszFind ? int(pszFind - pszText) : -1;
}
template<CcpCharPointer TPtr>
EckInlineNd int FindCharLastNotOf(
    _In_reads_(cchText) TPtr pszText,
    int cchText,
    _In_reads_(cchChars) ConstCharPointer_T<TPtr> pszChars,
    int cchChars,
    int posStart = -1) noexcept
{
    const auto pszFind = TcsCharLastNotOf(pszText, cchText, pszChars, cchChars, posStart);
    return pszFind ? int(pszFind - pszText) : -1;
}

template<CcpCharPointer TPtr>
EckInlineNd TPtr TrimStringLeft(_In_NLS_string_(cchText) TPtr pszText, int cchText) noexcept
{
    if (cchText < 0)
        cchText = (int)TcsLength(pszText);
    if (!cchText)
        return pszText;
    TPtr pFind;
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        pFind = (TPtr)TcsCharFirstNotOf(pszText, cchText, EckArgString(SpaceCharsA));
    else
        pFind = (TPtr)TcsCharFirstNotOf(pszText, cchText, EckArgString(SpaceCharsW));
    return pFind ? pFind : pszText + cchText;
}

template<CcpCharPointer TPtr>
EckInlineNd TPtr TrimStringRight(_In_NLS_string_(cchText) TPtr pszText, int cchText) noexcept
{
    if (cchText < 0)
        cchText = (int)TcsLength(pszText);
    if (!cchText)
        return pszText;
    TPtr pFind;
    if constexpr (std::is_same_v<CharFromPointer_T<TPtr>, char>)
        pFind = (TPtr)TcsCharLastNotOf(pszText, cchText, EckArgString(SpaceCharsA));
    else
        pFind = (TPtr)TcsCharLastNotOf(pszText, cchText, EckArgString(SpaceCharsW));
    return pFind ? pFind + 1 : pszText;
}

template<CcpCharPointer TPtr>
EckInlineNdCe std::basic_string_view<CharFromPointer_T<TPtr>> TrimString(
    _In_NLS_string_(cchText) TPtr pszText, int cchText) noexcept
{
    if (cchText < 0)
        cchText = (int)TcsLength(pszText);
    const auto pStart = TrimStringLeft(pszText, cchText);
    const auto pEnd = TrimStringRight(pStart, int(cchText - (pStart - pszText)));
    if (pStart >= pEnd)
        return {};
    return { pStart, size_t(pEnd - pStart) };
}

template<CcpCharPointer TPtr, class F>
inline void SplitString(
    _In_NLS_string_(cchText) TPtr pszText,
    int cchText,
    _In_NLS_string_(cchDiv) ConstCharPointer_T<TPtr> pszDiv,
    int cchDiv,
    int cSubTextExpected,
    F&& Processor) noexcept
{
    using TChar = CharFromPointer_T<TPtr>;
    if (cchText < 0)
        cchText = (int)TcsLength(pszText);
    if (cchDiv < 0)
        cchDiv = (int)TcsLength(pszDiv);
    if (!cchDiv)
    {
        Processor((TChar*)pszText, cchText);
        return;
    }

    auto pszFind = TcsStringLength(pszText, cchText, pszDiv, cchDiv);
    auto pszPrevFirst = pszText;
    int c{};
    while (pszFind)
    {
        EckCanCallbackContinue(Processor(
            (TChar*)pszPrevFirst, int(pszFind - pszPrevFirst)))
            return;
        ++c;
        if (c == cSubTextExpected)
            return;
        pszPrevFirst = pszFind + cchDiv;
        pszFind = TcsStringLength(pszPrevFirst, cchText - (pszPrevFirst - pszText), pszDiv, cchDiv);
    }
    Processor((TChar*)pszPrevFirst, int(pszText + cchText - pszPrevFirst));
}

template<CcpCharPointer TPtr, class F>
inline void SplitStringMultipleChar(
    _In_NLS_string_(cchText) TPtr pszText,
    int cchText,
    _In_NLS_string_(cchDiv) ConstCharPointer_T<TPtr> pszDiv,
    int cchDiv,
    int cSubTextExpected,
    F&& Processor) noexcept
{
    using TChar = CharFromPointer_T<TPtr>;
    if (cchText < 0)
        cchText = (int)TcsLength(pszText);
    if (cchDiv < 0)
        cchDiv = (int)TcsLength(pszDiv);

    auto pszFind = TcsCharFirstOf(pszText, cchText, pszDiv, cchDiv);
    auto pszPrevFirst = pszText;
    int c{};
    while (pszFind)
    {
        EckCanCallbackContinue(Processor(
            (TChar*)pszPrevFirst, int(pszFind - pszPrevFirst)))
            return;
        ++c;
        if (c == cSubTextExpected)
            return;
        pszPrevFirst = pszFind + 1;
        pszFind = TcsCharFirstOf(pszPrevFirst, cchText - (pszPrevFirst - pszText), pszDiv, cchDiv);
    }

    Processor((TChar*)pszPrevFirst, int(pszText + cchText - pszPrevFirst));
}

template<CcpNonConstCharPointer TPtr, CcpCharPointer TPtr2>
    requires IsSameChar_V<TPtr, TPtr2>
EckInline void SplitStringAndCut(
    _In_NLS_string_(cchText) TPtr pszText,
    int cchText,
    _In_NLS_string_(cchDiv) ConstCharPointer_T<TPtr> pszDiv,
    int cchDiv,
    Eck_Append_buffer_ std::vector<TPtr2>& vResult,
    int cSubTextExpected = 0) noexcept
{
    SplitString(pszText, cchText, pszDiv, cchDiv, cSubTextExpected,
        [&](TPtr pszStart, int cchSub) noexcept
        {
            *(pszStart + cchSub) = 0;
            vResult.emplace_back(pszStart);
        });
}

template<CcpNonConstCharPointer TPtr, CcpCharPointer TPtr2>
    requires IsSameChar_V<TPtr, TPtr2>
EckInline void SplitStringMultipleCharAndCut(
    _In_NLS_string_(cchText) TPtr pszText,
    int cchText,
    _In_NLS_string_(cchDiv) ConstCharPointer_T<TPtr> pszDiv,
    int cchDiv,
    Eck_Append_buffer_ std::vector<TPtr2>& vResult,
    int cSubTextExpected = 0) noexcept
{
    SplitStringMultipleChar(pszText, cchText, pszDiv, cchDiv, cSubTextExpected,
        [&](TPtr pszStart, int cchSub) noexcept
        {
            *(pszStart + cchSub) = 0;
            vResult.emplace_back(pszStart);
        });
}
ECK_NAMESPACE_END