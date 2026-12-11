#pragma once
#include "Utility.h"
#include "NativeWrapper.h"

ECK_NAMESPACE_BEGIN
enum : UINT
{
    MEMSF_INC_BLOCK_SIZE = 1u << 0,
    MEMSF_ONLY_TOP_BLOCK = 1u << 1,
};

template<class T>
concept CcpNonTypedMemorySetType = std::is_trivially_destructible_v<T>;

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
    UINT m_uFlags{ MEMSF_INC_BLOCK_SIZE | MEMSF_ONLY_TOP_BLOCK };
public:
    ECK_DISABLE_COPY_MOVE_DEF_CONS(CMemorySet);
public:
    virtual ~CMemorySet() noexcept
    {
        Clear();
    }

    [[nodiscard]] void* Allocate(
        size_t cbSize,
        size_t cbAlign = sizeof(void*)) noexcept
    {
        if (!cbSize)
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
                    return pNew;
                }
                m_pFreeHead = p->pNextFree;
            }
        }
        else
        {
            BLOCK* p{ m_pFreeHead }, * pPrev{};
            while (p)
            {
                const auto pEnd = (BYTE*)p + p->cbBlock;
                const auto pNew = StepToNextAlignmentBoundary((BYTE*)p, p->pFreeBegin, cbAlign);
                if (pNew + cbSize <= pEnd)
                {
                    p->pFreeBegin = pNew + cbSize;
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
        return pNew;
    }

    template<CcpNonTypedMemorySetType T, class... Ts>
    EckInlineNd T* AllocateType(Ts&&... Args) noexcept
    {
        static_assert(std::is_nothrow_constructible_v<T, Ts...>);
        const auto p = Allocate(sizeof(T), alignof(T));
        return p ? std::construct_at((T*)p, std::forward<Ts>(Args)...) : nullptr;
    }

    void Clear() noexcept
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
private:
    struct FREE_OBJECT
    {
        FREE_OBJECT* pNext;
    };
    struct FREE_BUCKET
    {
        FREE_OBJECT* pFirst;
        size_t cb;
        size_t cbAlign;
    };

    FREE_BUCKET m_SizeClass[MaximumSizeClass]{};
    size_t m_cSizeClass{};
private:
    static constexpr void NormalizeSizeAlignment(size_t& cbSize, size_t& cbAlign) noexcept
    {
        cbAlign = std::max(cbAlign, alignof(FREE_OBJECT));
        cbSize = AlignedSize(std::max(cbSize, sizeof(FREE_OBJECT)), cbAlign);
    }

    FREE_BUCKET* LookupSizeClass(size_t cb, size_t cbAlign) noexcept
    {
        for (auto p = m_SizeClass; p != m_SizeClass + m_cSizeClass; ++p)
        {
            if (p->cb == cb && p->cbAlign == cbAlign)
                return p;
        }
        return nullptr;
    }

    FREE_BUCKET* FindSizeClass(size_t cb, size_t cbAlign) noexcept
    {
        if (const auto p = LookupSizeClass(cb, cbAlign))
            return p;
        if (m_cSizeClass == MaximumSizeClass)
            return nullptr;
        const auto p = &m_SizeClass[m_cSizeClass++];
        p->cb = cb;
        p->cbAlign = cbAlign;
        p->pFirst = nullptr;
        return p;
    }
public:
    [[nodiscard]] void* AllocateFreeable(
        size_t cbSize,
        size_t cbAlign = sizeof(void*)) noexcept
    {
        if (!cbSize)
            return nullptr;
        NormalizeSizeAlignment(cbSize, cbAlign);
        if (const auto pClass = FindSizeClass(cbSize, cbAlign))
            if (const auto p = pClass->pFirst)
            {
                pClass->pFirst = p->pNext;
                return p;
            }
        return Allocate(cbSize, std::max(cbAlign, alignof(FREE_OBJECT)));
    }

    bool Free(
        void* p,
        size_t cbSize,
        size_t cbAlign = sizeof(void*)) noexcept
    {
        if (!p)
            return true;
        NormalizeSizeAlignment(cbSize, cbAlign);
        const auto pClass = LookupSizeClass(cbSize, cbAlign);
        if (!pClass)
            return false;
        const auto pObj = (FREE_OBJECT*)p;
        pObj->pNext = pClass->pFirst;
        pClass->pFirst = pObj;
        return true;
    }

    template<CcpNonTypedMemorySetType T, class... Ts>
    EckInlineNd T* AllocateFreeableType(Ts&&... Args) noexcept
    {
        static_assert(std::is_nothrow_constructible_v<T, Ts...>);
        const auto p = AllocateFreeable(sizeof(T), alignof(T));
        return p ? std::construct_at((T*)p, std::forward<Ts>(Args)...) : nullptr;
    }

    template<CcpNonTypedMemorySetType T>
    EckInlineNd void FreeType(T* p) noexcept
    {
        Free(p, sizeof(T), alignof(T));
    }

    void Clear() noexcept
    {
        m_cSizeClass = 0;
        CMemorySet::Clear();
    }

    void ClearRecord() noexcept
    {
        m_cSizeClass = 0;
        CMemorySet::ClearRecord();
    }
};

// WARNING 禁止调用已被覆盖的基类函数
template<class T_>
class CTypedMemorySet : public CMemorySet
{
public:
    using T = T_;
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
                    std::destroy_at((T*)pFirst + (i - 1));
            }
            pBlock = pBlock->pNext;
        }
    }
public:
    CTypedMemorySet() noexcept
    {
        SetMinimumObjectSize(sizeof(T) - 1);
    }
    ~CTypedMemorySet() noexcept
    {
        Destroy();
    }

    template<class... Ts>
    EckInline T* Allocate(Ts&&... Args) noexcept
    {
        static_assert(std::is_nothrow_constructible_v<T, Ts...>);
        const auto p = CMemorySet::Allocate(sizeof(T), alignof(T));
        return p ? std::construct_at((T*)p, std::forward<Ts>(Args)...) : nullptr;
    }

    void Clear() noexcept
    {
        Destroy();
        CMemorySet::Clear();
    }

    void ClearRecord() noexcept
    {
        Destroy();
        CMemorySet::ClearRecord();
    }
};
ECK_NAMESPACE_END