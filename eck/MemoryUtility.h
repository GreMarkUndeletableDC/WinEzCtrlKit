#pragma once
#include "ECK.h"

ECK_NAMESPACE_BEGIN
template<class TPtr>
concept CcpPointer = std::is_pointer_v<TPtr> || std::is_null_pointer_v<TPtr>;

template<CcpPointer TPtr, CcpPointer TSrc>
_Post_equal_to_(Dst) EckInline TPtr MemCopy(
    _Out_writes_bytes_all_(Len) TPtr Dst,
    _In_reads_bytes_(Len) TSrc Src,
    size_t Len) noexcept
{
    if (!Len)
        return Dst;
    return (TPtr)memcpy(Dst, Src, Len);
}

template<CcpPointer TPtr, CcpPointer TSrc>
_Post_equal_to_(Dst) EckInline TPtr MemMove(
    _Out_writes_bytes_all_(Len) TPtr Dst,
    _In_reads_bytes_(Len) TSrc Src,
    size_t Len) noexcept
{
    if (!Len)
        return Dst;
    return (TPtr)memmove(Dst, Src, Len);
}

template<CcpPointer TPtr>
_Post_equal_to_(Dst) EckInline TPtr MemSet(
    _Out_writes_bytes_all_(Len) TPtr Dst,
    BYTE Val,
    size_t Len) noexcept
{
    if (!Len)
        return Dst;
    return (TPtr)memset(Dst, Val, Len);
}

template<CcpPointer TPtr>
_Post_equal_to_(Dst) EckInline TPtr MemZero(
    _Out_writes_bytes_all_(Len) TPtr Dst, size_t Len) noexcept
{
    return MemSet(Dst, 0, Len);
}

EckInline int MemCompare(
    _In_reads_bytes_(Len) PCVOID Mem1,
    _In_reads_bytes_(Len) PCVOID Mem2,
    size_t Len) noexcept
{
    if (!Len)
        return 0;
    return memcmp(Mem1, Mem2, Len);
}
EckInline int MemCompare2(
    _In_reads_bytes_(Len1) PCVOID Mem1,
    _In_reads_bytes_(Len2) PCVOID Mem2,
    size_t Len1,
    size_t Len2) noexcept
{
    const auto r = MemCompare(Mem1, Mem2, std::min(Len1, Len2));
    if (r)
        return r;
    if (Len1 < Len2)
        return -1;
    if (Len1 > Len2)
        return 1;
    return 0;
}

EckInlineNd bool MemEqual(
    _In_reads_bytes_(Len) PCVOID Mem1,
    _In_reads_bytes_(Len) PCVOID Mem2,
    size_t Len) noexcept
{
    return MemCompare(Mem1, Mem2, Len) == 0;
}
EckInlineNd bool MemEqual2(
    _In_reads_bytes_(Len1) PCVOID Mem1,
    _In_reads_bytes_(Len2) PCVOID Mem2,
    size_t Len1,
    size_t Len2) noexcept
{
    if (Len1 != Len2)
        return false;
    return MemEqual(Mem1, Mem2, Len1);
}

template<CcpPointer TPtr, CcpPointer TPattern>
_Ret_maybenull_ EckInline TPtr MemMemory(
    _In_reads_bytes_(Len) TPtr Mem,
    size_t Len,
    _In_reads_bytes_(SubLen) TPattern SubMem,
    size_t SubLen) noexcept
{
    if (Len < SubLen)
        return nullptr;
    if (!SubLen)
        return (TPtr)Mem;
    const auto pEnd = (PCBYTE)Mem + Len - SubLen + 1;
    for (auto p = (PCBYTE)Mem; p < pEnd; ++p)
    {
        const auto pFind = (PCBYTE)memchr(p, *(PCBYTE)SubMem, pEnd - p);
        if (!pFind)
            return nullptr;
        if (memcmp(pFind, SubMem, SubLen) == 0)
            return (TPtr)pFind;
        p = pFind;
    }
    return nullptr;
}

template<CcpPointer TPtr, CcpPointer TPattern>
_Ret_maybenull_ EckInline TPtr MemRMemory(
    _In_reads_bytes_(Len) TPtr Mem,
    size_t Len,
    _In_reads_bytes_(SubLen) TPattern SubMem,
    size_t SubLen,
    size_t posStart = SIZE_MAX) noexcept
{
    if (Len < SubLen)
        return nullptr;
    const auto pBegin = (PCBYTE)Mem;
    auto p = pBegin + std::min(posStart, Len - SubLen);
    if (!SubLen)
        return (TPtr)p;
    for (;;)
    {
        if (*p == *(PCBYTE)SubMem && memcmp(p, SubMem, SubLen) == 0)
            return (TPtr)p;
        if (p == pBegin)
            break;
        --p;
    }
    return nullptr;
}


EckInlineNd size_t FindMemory(
    _In_reads_bytes_(cbMain) PCVOID pMain,
    size_t cbMain,
    _In_reads_bytes_(cbSub) PCVOID pSub,
    size_t cbSub,
    size_t posStart = 0) noexcept
{
    if (posStart > cbMain)
        return SIZE_MAX;
    const auto pFind = MemMemory((PCBYTE)pMain + posStart, cbMain - posStart, pSub, cbSub);
    return pFind ? ((PCBYTE)pFind - (PCBYTE)pMain) : SIZE_MAX;
}
EckInlineNd size_t RFindMemory(
    _In_reads_bytes_(cbMain) PCVOID pMain,
    size_t cbMain,
    _In_reads_bytes_(cbSub) PCVOID pSub,
    size_t cbSub,
    size_t posStart = SIZE_MAX) noexcept
{
    if (!cbSub)
        return std::min(posStart, cbMain);
    const auto pFind = MemRMemory(pMain, cbMain, pSub, cbSub, posStart);
    return pFind ? ((PCBYTE)pFind - (PCBYTE)pMain) : SIZE_MAX;
}

template<class TProcesser, CcpPointer TPtr, CcpPointer TPtr2>
inline void SplitMemory(
    TPtr pMain, size_t cbMain,
    TPtr2 pDiv, size_t cbDiv,
    int cSubBinExpected,
    TProcesser&& Processer) noexcept
{
    if (!cbDiv)
    {
        Processer(pMain, cbMain);
        return;
    }
    const auto pBegin = (PCBYTE)pMain;
    const auto pEnd = pBegin + cbMain;
    auto pFind = (PCBYTE)MemMemory(pBegin, cbMain, pDiv, cbDiv);
    auto pPrevFirst = pBegin;
    int c{};
    while (pFind)
    {
        EckCanCallbackContinue(Processer((TPtr)pPrevFirst, pFind - pPrevFirst))
            return;
        ++c;
        if (c == cSubBinExpected)
            return;
        pPrevFirst = pFind + cbDiv;
        pFind = (PCBYTE)MemMemory(pPrevFirst, cbMain - (pPrevFirst - pBegin), pDiv, cbDiv);
    }
    Processer((TPtr)pPrevFirst, pEnd - pPrevFirst);
}
ECK_NAMESPACE_END