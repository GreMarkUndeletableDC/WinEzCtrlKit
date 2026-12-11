#pragma once
#include "Utility.h"
#include "NativeWrapper.h"

ECK_NAMESPACE_BEGIN
enum : UINT
{
    MEMSF_INC_BLOCK_SIZE = 1u << 0,
    MEMSF_ZERO_INIT = 1u << 1,
    MEMSF_ONLY_TOP_BLOCK = 1u << 2,
};

class CMemorySet
{
protected:
    struct BLOCK
    {
        BLOCK* pNext;
        BLOCK* pNextFree;
        BYTE* pFreeBegin;
        size_t cbBlock;
    };

    BLOCK* m_pBlockHead{};
    BLOCK* m_pFreeHead{};
    size_t m_cbBlockBase{ 4096 };
    size_t m_cbBlock{ 4096 };
    size_t m_cbMin{ sizeof(void*) };
    UINT m_uFlags{ MEMSF_INC_BLOCK_SIZE };
public:
    CMemorySet() = default;
    ECK_DISABLE_COPY_MOVE(CMemorySet);
public:
    ~CMemorySet() noexcept
    {
        Free();
    }

    [[nodiscard]] void* Allocate(
        size_t cbSize,
        size_t cbAlign = sizeof(void*)) noexcept
    {
        if (cbSize == 0)
            return nullptr;
        cbSize = AlignedSize(cbSize, cbAlign);

        if (m_uFlags & MEMSF_ONLY_TOP_BLOCK)
        {
            if (const auto p = m_pFreeHead)
            {
                const auto pEnd = (BYTE*)p + p->cbBlock;
                const auto pNew = StepToNextAlignmentBoundary((BYTE*)p, p->pFreeBegin, cbAlign);
                if (pNew + cbSize <= pEnd)
                {
                    p->pFreeBegin = pNew + cbSize;
                    if (m_uFlags & MEMSF_ZERO_INIT)
                        RtlZeroMemory(pNew, cbSize);
                    return pNew;
                }
                m_pFreeHead = p->pNextFree;
            }
        }
        else
        {
            BLOCK* p{ m_pFreeHead }, *pPrev{};
            while (p)
            {
                const auto pEnd = (BYTE*)p + p->cbBlock;
                const auto pNew = StepToNextAlignmentBoundary((BYTE*)p, p->pFreeBegin, cbAlign);
                if (pNew + cbSize <= pEnd)
                {
                    p->pFreeBegin = pNew + cbSize;
                    if (m_uFlags & MEMSF_ZERO_INIT)
                        RtlZeroMemory(pNew, cbSize);
                    return pNew;
                }
                else if (size_t(pEnd - p->pFreeBegin) <= m_cbMin)
                {
                    if (pPrev)
                        pPrev->pNextFree = p->pNextFree;
                    else
                        m_pFreeHead = p->pNextFree;
                }
                else
                    pPrev = p;
                p = p->pNextFree;
            }
        }

        if (m_pBlockHead && (m_uFlags & MEMSF_INC_BLOCK_SIZE))
            m_cbBlock *= 2;
        const size_t cbBlock = AlignedSize(
            std::max(m_cbBlock, sizeof(BLOCK) + cbAlign + cbSize), 4096);
        const auto pBlock = (BLOCK*)VAllocate(cbBlock);
        if (!pBlock)
            return nullptr;
        const auto pNew = StepToNextAlignmentBoundary(
            (BYTE*)pBlock, (BYTE*)pBlock + sizeof(BLOCK), cbAlign);
        pBlock->pNext = m_pBlockHead;
        pBlock->pNextFree = m_pFreeHead;
        pBlock->pFreeBegin = pNew + cbSize;
        pBlock->cbBlock = cbBlock;
        m_pBlockHead = m_pFreeHead = pBlock;
        if (m_uFlags & MEMSF_ZERO_INIT)
            RtlZeroMemory(pNew, cbSize);
        return pNew;
    }

    template<class T>
        requires std::is_trivially_destructible_v<T>
    EckInlineNd T* AllocateType()
    {
        const auto p = Allocate(sizeof(T), alignof(T));
        return p ? ::new(p) T : nullptr;
    }

    void Free() noexcept
    {
        auto p{ m_pBlockHead };
        while (p)
        {
            auto pNext{ p->pNext };
            VFree(p);
            p = pNext;
        }
        m_pBlockHead = m_pFreeHead = nullptr;
        m_cbBlock = m_cbBlockBase;
    }

    void ClearRecord() noexcept
    {
        if (m_uFlags & MEMSF_ONLY_TOP_BLOCK)
        {
            for (auto p = m_pBlockHead; p; p = p->pNext)
            {
                p->pFreeBegin = (BYTE*)p + sizeof(BLOCK);
                p->pNextFree = p->pNext;
            }
            m_pFreeHead = m_pBlockHead;
            return;
        }

        BLOCK* pPrev{};
        auto p{ m_pBlockHead };
        while (p)
        {
            const auto pNext = p->pNext;
            p->pFreeBegin = (BYTE*)p + sizeof(BLOCK);
            p->pNextFree = pPrev;
            pPrev = p;
            p = pNext;
        }
        m_pFreeHead = pPrev;
    }

    void SetBlockSize(size_t cb) noexcept
    {
        m_cbBlockBase = m_cbBlock = cb;
    }
    size_t GetBlockSize() const noexcept
    {
        return m_cbBlockBase;
    }

    void SetMinimumObjectSize(size_t cb) noexcept
    {
        m_cbMin = cb;
    }
    size_t GetMinimumObjectSize() const noexcept
    {
        return m_cbMin;
    }

    void SetFlags(UINT u) noexcept
    {
        m_uFlags = u;
    }
    UINT GetFlags() const noexcept
    {
        return m_uFlags;
    }

    struct STATS
    {
        size_t cBlock;
        size_t cFreeBlock;
        size_t cbCommitted;
        size_t cbUsed;
        size_t cbWasted;
        size_t cbWastedMax;
        size_t cbBlockMax;
    };

    [[nodiscard]] STATS QueryStatistics() const noexcept
    {
        STATS s{};
        for (auto p = m_pBlockHead; p; p = p->pNext)
        {
            ++s.cBlock;
            s.cbCommitted += p->cbBlock;
            if (p->cbBlock > s.cbBlockMax)
                s.cbBlockMax = p->cbBlock;
            const auto cbUsed = size_t(p->pFreeBegin - ((BYTE*)p + sizeof(BLOCK)));
            const auto cbWasted = p->cbBlock - sizeof(BLOCK) - cbUsed;
            s.cbUsed += cbUsed;
            s.cbWasted += cbWasted;
            if (cbWasted > s.cbWastedMax)
                s.cbWastedMax = cbWasted;
        }
        for (auto p = m_pFreeHead; p; p = p->pNextFree)
            ++s.cFreeBlock;
        return s;
    }
};

class CFreeableMemorySet : public CMemorySet
{
public:
    static constexpr size_t MaximumSizeClass = 8;

    struct FREE_OBJECT
    {
        FREE_OBJECT* pNext;
        size_t cb;
    };
private:
    FREE_OBJECT m_SizeClass[MaximumSizeClass]{};
    size_t m_cSizeClass{};
private:
    static size_t NormalizeAlign(size_t cbAlign) noexcept
    {
        return cbAlign > alignof(FREE_OBJECT) ? cbAlign : alignof(FREE_OBJECT);
    }

    static size_t NormalizeSize(size_t cbSize, size_t cbAlign) noexcept
    {
        const auto cb = AlignedSize(cbSize, NormalizeAlign(cbAlign));
        return cb > sizeof(FREE_OBJECT) ? cb : sizeof(FREE_OBJECT);
    }

    [[nodiscard]] FREE_OBJECT* FindSizeClass(size_t cb) noexcept
    {
        for (auto p = m_SizeClass; p != m_SizeClass + m_cSizeClass; ++p)
        {
            if (p->cb == cb)
                return p;
        }
        if (m_cSizeClass == MaximumSizeClass)
            return nullptr;
        const auto p = &m_SizeClass[m_cSizeClass++];
        p->cb = cb;
        return p;
    }

    void ClearFreeList() noexcept
    {
        for (size_t i = 0; i < m_cSizeClass; ++i)
            m_SizeClass[i].pNext = nullptr;
        m_cSizeClass = 0;
    }

public:
    [[nodiscard]] void* Allocate(
        size_t cbSize,
        size_t cbAlign = sizeof(void*)) noexcept
    {
        if (!cbSize)
            return nullptr;
        const auto cb = NormalizeSize(cbSize, cbAlign);
        if (const auto pClass = FindSizeClass(cb))
        {
            if (const auto p = pClass->pNext)
            {
                pClass->pNext = p->pNext;
                if (GetFlags() & MEMSF_ZERO_INIT)
                    RtlZeroMemory(p, cb);
                return p;
            }
        }
        return CMemorySet::Allocate(cb, NormalizeAlign(cbAlign));
    }

    bool Deallocate(
        void* p,
        size_t cbSize,
        size_t cbAlign = sizeof(void*)) noexcept
    {
        if (!p)
            return true;
        const auto cb = NormalizeSize(cbSize, cbAlign);
        const auto pClass = FindSizeClass(cb);
        if (!pClass)
            return false;
        const auto pObj = (FREE_OBJECT*)p;
        pObj->pNext = pClass->pNext;
        pClass->pNext = pObj;
        return true;
    }

    template<class T>
        requires std::is_trivially_destructible_v<T>
    EckInlineNd T* AllocateType()
    {
        const auto p = Allocate(sizeof(T), alignof(T));
        return p ? ::new(p) T : nullptr;
    }

    template<class T>
        requires std::is_trivially_destructible_v<T>
    EckInlineNd void DeallocateType(T* p) noexcept
    {
        Deallocate(p, sizeof(T), alignof(T));
    }

    void Free() noexcept
    {
        ClearFreeList();
        CMemorySet::Free();
    }

    void ClearRecord() noexcept
    {
        ClearFreeList();
        CMemorySet::ClearRecord();
    }
};

template<class T_>
class CTypedMemorySet : private CMemorySet
{
public:
    using T = T_;
    using TPointer = T*;

    using CMemorySet::SetBlockSize;
    using CMemorySet::GetBlockSize;
    using CMemorySet::SetMinimumObjectSize;
    using CMemorySet::GetMinimumObjectSize;
    using CMemorySet::SetFlags;
    using CMemorySet::GetFlags;
    using STATS = CMemorySet::STATS;
    using CMemorySet::QueryStatistics;

    CTypedMemorySet() noexcept
    {
        SetMinimumObjectSize(sizeof(T) - 1);
    }

private:
    void Destroy() noexcept
    {
        auto pBlock{ m_pBlockHead };
        while (pBlock)
        {
            const auto pFirst = StepToNextAlignmentBoundary(
                (BYTE*)pBlock,
                (BYTE*)pBlock + sizeof(CMemorySet::BLOCK),
                alignof(T));
            if (pBlock->pFreeBegin > pFirst)
            {
                const auto cObject = size_t(pBlock->pFreeBegin - pFirst) / sizeof(T);
                for (auto i = cObject; i > 0; --i)
                    std::destroy_at((TPointer)pFirst + (i - 1));
            }
            pBlock = pBlock->pNext;
        }
    }
public:
    ~CTypedMemorySet() noexcept
    {
        Destroy();
    }

    template<class... TParam>
    EckInline TPointer Allocate(TParam&&... Args)
    {
        const auto p = CMemorySet::Allocate(sizeof(T), alignof(T));
        if (!p)
            return nullptr;
        return std::construct_at((T*)p, std::forward<TParam>(Args)...);
    }

    template<class... TParam>
    EckInline TPointer AllocateArray(size_t cBlock, TParam&&... Args)
    {
        if (!cBlock)
            return nullptr;
        const auto p = CMemorySet::Allocate(cBlock * sizeof(T), alignof(T));
        if (!p)
            return nullptr;
        for (auto p0 = (TPointer)p; p0 < (TPointer)p + cBlock; ++p0)
            std::construct_at(p0, Args...);
        return (TPointer)p;
    }

    void Free() noexcept
    {
        Destroy();
        CMemorySet::Free();
    }

    void ClearRecord() noexcept
    {
        Destroy();
        CMemorySet::ClearRecord();
    }
};
ECK_NAMESPACE_END