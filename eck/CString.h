#pragma once
#pragma warning(disable : 4996)
#include "Allocator.h"
#include "PathUtility.h"
#include "Utility.h"
#include "StringConvert.h"

ECK_NAMESPACE_BEGIN
template<CcpChar TChar>
using TStringDefaultAllocator = CDefaultAllocator<TChar, int>;

template<CcpChar TChar_, class TCharTraits_, class TAllocator_>
class CStringT;

template<class TCharTraits, class TAllocator>
CStringT<WCHAR, TCharTraits, TAllocator> EcdMultiByteToWide(PCSTR pszText, int cch, int uCP) noexcept;

template<CcpChar TChar_>
struct CCharTraits
{
    using TChar = void;
};

template<>
struct CCharTraits<WCHAR>
{
    using TChar = WCHAR;
    EckInline static int FormatV(PWSTR pszBuf, int cchBuf, PCWSTR pszFmt, va_list vl) noexcept
    {
        return __stdio_common_vswprintf(
            _CRT_INTERNAL_LOCAL_PRINTF_OPTIONS |
            _CRT_INTERNAL_PRINTF_STANDARD_SNPRINTF_BEHAVIOR,
            pszBuf, (size_t)cchBuf, pszFmt, nullptr, vl);
    }
};

template<>
struct CCharTraits<CHAR>
{
    using TChar = CHAR;
    EckInline static int FormatV(PSTR pszBuf, int cchBuf, PCSTR pszFmt, va_list vl) noexcept
    {
        return __stdio_common_vsprintf(
            _CRT_INTERNAL_LOCAL_PRINTF_OPTIONS |
            _CRT_INTERNAL_PRINTF_STANDARD_SNPRINTF_BEHAVIOR,
            pszBuf, (size_t)cchBuf, pszFmt, nullptr, vl);
    }
};

template<CcpChar TChar>
using TStringDefaultTraits = CCharTraits<TChar>;

template<
    CcpChar TChar_,
    class TCharTraits_ = TStringDefaultTraits<TChar_>,
    class TAllocator_ = TStringDefaultAllocator<TChar_>
>
class CStringT
{
public:
    using TChar = TChar_;
    using TCharTraits = TCharTraits_;
    using TAllocator = TAllocator_;

    using TAllocatorTraits = CAllocatorTraits<TAllocator>;
    using TPointer = TChar*;
    using TConstPointer = const TChar*;

    using TIterator = TPointer;
    using TConstIterator = TConstPointer;
    using TReverseIterator = std::reverse_iterator<TIterator>;
    using TConstReverseIterator = std::reverse_iterator<TConstIterator>;

    using TNtString = std::conditional_t<std::is_same_v<TChar, CHAR>, ANSI_STRING, UNICODE_STRING>;

    static_assert(std::is_same_v<typename TAllocatorTraits::size_type, int>);
private:
    union
    {
        TPointer m_pszText;
        TChar m_szLocal[16 / sizeof(TChar)]{};
    };
    int m_cchText{};
    int m_cchCapacity{ ARRAYSIZE(m_szLocal) };

    [[no_unique_address]] TAllocator m_Alloc{};

    static constexpr void ResetThat(CStringT& x)
    {
        x.m_pszText = nullptr;// 保证清空指针和截断sso缓冲区
        x.m_cchText = 0;
        x.m_cchCapacity = LocalBufferSize;
    }
public:
    constexpr static int LocalBufferSize = ARRAYSIZE(m_szLocal);
    constexpr static int EnsureNotLocalBufferSize = ARRAYSIZE(m_szLocal) * 3 / 2;

    CStringT() = default;

    explicit CStringT(const TAllocator& Al) : m_Alloc{ Al } {}

    explicit CStringT(int cchInit)
    {
        ReSize(cchInit);
    }

    CStringT(int cchInit, const TAllocator& Al) : m_Alloc{ Al }
    {
        ReSize(cchInit);
    }

    CStringT(TConstPointer psz, int cchText, const TAllocator& Al = TAllocator{}) : m_Alloc{ Al }
    {
        Assign(psz, cchText);
    }

    CStringT(TConstPointer psz, const TAllocator& Al = TAllocator{})
        : CStringT(psz, psz ? (int)TcsLength(psz) : 0, Al)
    {
    }

    CStringT(const CStringT& x)
        : m_Alloc{ TAllocatorTraits::select_on_container_copy_construction(x.m_Alloc) }
    {
        Assign(x.Data(), x.Size());
    }

    CStringT(CStringT&& x) noexcept
        : m_cchText{ x.m_cchText }, m_cchCapacity{ x.m_cchCapacity }, m_Alloc{ std::move(x.m_Alloc) }
    {
        std::copy(std::begin(x.m_szLocal), std::end(x.m_szLocal), std::begin(m_szLocal));
        ResetThat(x);
    }

    template<class U, class V>
    CStringT(const std::basic_string<TChar, U, V>& s, const TAllocator& Al = TAllocator{})
        : CStringT(s.data(), (int)s.size(), Al)
    {
    }

    template<class U>
    CStringT(std::basic_string_view<TChar, U> sv, const TAllocator& Al = TAllocator{})
        : CStringT(sv.data(), (int)sv.size(), Al)
    {
    }

    CStringT(TNtString nts, const TAllocator& Al = TAllocator{})
        :CStringT(nts.Buffer, nts.Buffer ? (int)(nts.Length / sizeof(TChar)) : 0, Al)
    {
    }

    ~CStringT()
    {
        if (!IsLocal())
            m_Alloc.deallocate(m_pszText, m_cchCapacity);
    }

    EckInline CStringT& operator=(TConstPointer pszSrc)
    {
        if (pszSrc)
            Assign(pszSrc);
        else
            Clear();
        return *this;
    }

    EckInline CStringT& operator=(const CStringT& x)
    {
        if (this == &x)
            return *this;
        if constexpr (TAllocatorTraits::propagate_on_container_copy_assignment::value)
        {
            if constexpr (TAllocatorTraits::is_always_equal::value)
                m_Alloc = x.m_Alloc;
            else if (m_Alloc != x.m_Alloc)
                m_Alloc = x.m_Alloc;
        }

        Assign(x.Data(), x.Size());
        return *this;
    }

    EckInline CStringT& operator=(CStringT&& x) noexcept
    {
        if (this == &x)
            return *this;
        if constexpr (TAllocatorTraits::propagate_on_container_move_assignment::value)
        {
            if constexpr (TAllocatorTraits::is_always_equal::value)
                m_Alloc = std::move(x.m_Alloc);
            else if (m_Alloc != x.m_Alloc)
            {
                if (!IsLocal())
                {
                    m_Alloc.deallocate(m_pszText, m_cchCapacity);
                    ResetThat(*this);
                }
                m_Alloc = std::move(x.m_Alloc);
            }
        }
        else if constexpr (!TAllocatorTraits::is_always_equal::value)
            if (m_Alloc != x.m_Alloc)
            {
                Assign(x.Data(), x.Size());
                return *this;
            }
        std::swap(m_szLocal, x.m_szLocal);
        std::swap(m_cchText, x.m_cchText);
        std::swap(m_cchCapacity, x.m_cchCapacity);
        return *this;
    }

    template<class U, class V>
    EckInline CStringT& operator=(const std::basic_string<TChar, U, V>& x)
    {
        Assign(x.data(), (int)x.size());
        return *this;
    }

    template<class U>
    EckInline CStringT& operator=(std::basic_string_view<TChar, U> x)
    {
        Assign(x.data(), (int)x.size());
        return *this;
    }

    EckInline CStringT& operator=(TNtString x)
    {
        Assign(x.Buffer, x.Buffer ? int(x.Length / sizeof(TChar)) : 0);
        return *this;
    }

    EckInlineNdCe TChar& At(int x) noexcept { EckAssert(x >= 0 && x < Size()); return *(Data() + x); }
    EckInlineNdCe TChar At(int x) const noexcept { EckAssert(x >= 0 && x < Size()); return *(Data() + x); }
    EckInlineNdCe TChar& operator[](int x) noexcept { return At(x); }
    EckInlineNdCe TChar operator[](int x) const noexcept { return At(x); }

    EckInlineNdCe TChar& Front() noexcept { return At(0); }
    EckInlineNdCe TChar Front() const noexcept { return At(0); }
    EckInlineNdCe TChar& Back() noexcept { return At(Size() - 1); }
    EckInlineNdCe TChar Back() const noexcept { return At(Size() - 1); }

    EckInlineNd TAllocator GetAllocator() const noexcept { return m_Alloc; }
    EckInlineNdCe int Size() const noexcept { return m_cchText; }
    EckInlineNdCe bool IsEmpty() const noexcept { return Size() == 0; }
    EckInlineNdCe size_t ByteSize() const noexcept { return (m_cchText + 1) * sizeof(TChar); }
    EckInlineNdCe size_t ByteSizePure() const noexcept { return m_cchText * sizeof(TChar); }
    EckInlineNdCe int Capacity() const noexcept { return m_cchCapacity; }
    EckInlineNdCe bool IsLocal() const noexcept { return Capacity() == LocalBufferSize; }
    EckInlineNdCe size_t ByteCapacity() const noexcept { return m_cchCapacity * sizeof(TChar); }
    EckInlineNdCe TPointer Data() noexcept { return IsLocal() ? m_szLocal : m_pszText; }
    EckInlineNdCe TConstPointer Data() const noexcept { return IsLocal() ? m_szLocal : m_pszText; }

    // 返回实际复制的字符数
    int Assign(TConstPointer pszSrc, int cchSrc = -1)
    {
        if (!pszSrc)
        {
            EckAssert(!cchSrc);
            Clear();
            return 0;
        }
        if (cchSrc < 0)
            cchSrc = (int)TcsLength(pszSrc);
        ReSizeExtra(cchSrc);
        TcsCopyLengthEnd(Data(), pszSrc, cchSrc);
        return cchSrc;
    }

    EckInline int Assign(TNtString nts)
    {
        return Assign(nts.Buffer, nts.Buffer ? int(nts.Length / sizeof(TChar)) : 0);
    }

    template<class U, class V>
    EckInline int Assign(const std::basic_string<TChar, U, V>& x)
    {
        return Assign(x.data(), (int)x.size());
    }

    template<class U>
    EckInline int Assign(std::basic_string_view<TChar, U> sv)
    {
        return Assign(sv.data(), (int)sv.size());
    }

    EckInline int AssignBSTR(BSTR bstr)
    {
        if (!bstr)
        {
            Clear();
            return 0;
        }

        const auto cchBstr = (int)SysStringLen(bstr);
        if constexpr (std::is_same_v<TChar, CHAR>)
        {
            const int cch = WideCharToMultiByte(CP_ACP, WC_COMPOSITECHECK, bstr, cchBstr,
                nullptr, 0, nullptr, nullptr);
            if (cch)
            {
                ReSize(cch);
                return WideCharToMultiByte(CP_ACP, WC_COMPOSITECHECK, bstr, cchBstr,
                    Data(), cch, nullptr, nullptr);
            }
            Clear();
            return 0;
        }
        else
            return Assign(bstr, cchBstr);
    }

    int AssignSTRRET(const STRRET& strret, PITEMIDLIST pidl = nullptr)
    {
        switch (strret.uType)
        {
        case STRRET_WSTR:
            if constexpr (std::is_same_v<TChar, WCHAR>)
                return Assign(strret.pOleStr);
            else
            {
                if (!strret.pOleStr)
                {
                    Clear();
                    return 0;
                }
                const int cchSrc = (int)TcsLength(strret.pOleStr);
                const int cchDst = WideCharToMultiByte(CP_ACP, WC_COMPOSITECHECK,
                    strret.pOleStr, cchSrc, nullptr, 0, nullptr, nullptr);
                if (cchDst <= 0)
                {
                    Clear();
                    return 0;
                }
                ReSize(cchDst);
                return WideCharToMultiByte(CP_ACP, WC_COMPOSITECHECK,
                    strret.pOleStr, cchSrc, Data(), cchDst, nullptr, nullptr);
            }
        case STRRET_OFFSET:
            EckAssert(pidl);
            return Assign((TConstPointer)((PCBYTE)pidl + strret.uOffset));
        case STRRET_CSTR:
            if constexpr (std::is_same_v<TChar, CHAR>)
                return Assign(strret.cStr);
            else
            {
                const int cchDst = MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED,
                    strret.cStr, -1, nullptr, 0);
                if (cchDst <= 1)
                {
                    Clear();
                    return 0;
                }
                ReSize(cchDst - 1);
                MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED,
                    strret.cStr, -1, Data(), cchDst);
                return cchDst - 1;
            }
        }
        return 0;
    }

    void Attach(const OWNED_RAW_BUFFER& Buffer) noexcept
    {
        EckAssert(!(Buffer.cbCapacity & 1) && Buffer.cbValid <= Buffer.cbCapacity);
        if (!IsLocal())
            m_Alloc.deallocate(m_pszText, m_cchCapacity);
        if (Buffer.pData)
        {
            m_pszText = (TChar*)Buffer.pData;
            EckAssert(!(Buffer.cbValid % sizeof(TChar)) && !(Buffer.cbCapacity % sizeof(TChar)));
            m_cchText = int(Buffer.cbValid / sizeof(TChar));
            m_cchCapacity = int(Buffer.cbCapacity / sizeof(TChar));
            EckAssert(m_cchCapacity != LocalBufferSize);
        }
        else
            ResetThat(*this);
    }
    void Detach(_Out_ OWNED_RAW_BUFFER& Buffer) noexcept
    {
        if (IsLocal())
        {
            const auto p = m_Alloc.allocate(EnsureNotLocalBufferSize);
            TcsCopyLength(p, m_szLocal, m_cchText + 1);
            Buffer.pData = p;
            Buffer.cbValid = m_cchText * sizeof(TChar);
            Buffer.cbCapacity = EnsureNotLocalBufferSize * sizeof(TChar);
        }
        else
        {
            Buffer.pData = m_pszText;
            Buffer.cbValid = m_cchText * sizeof(TChar);
            Buffer.cbCapacity = m_cchCapacity * sizeof(TChar);
            ResetThat(*this);
        }
    }

    CStringT& PushBack(TConstPointer pszSrc, int cchSrc = -1)
    {
        if (!pszSrc)
            return *this;
        if (cchSrc < 0)
            cchSrc = (int)TcsLength(pszSrc);
        ReSizeExtra(Size() + cchSrc);
        TcsCopyLengthEnd(Data() + Size() - cchSrc, pszSrc, cchSrc);
        return *this;
    }

    EckInline CStringT& PushBack(const CStringT& rs)
    {
        return PushBack(rs.Data(), rs.Size());
    }

    EckInline TPointer PushBack(int cch)
    {
        EckAssert(cch >= 0);
        ReSizeExtra(Size() + cch);
        return Data() + Size() - cch;
    }

    template<class U, class V>
    EckInline CStringT& PushBack(const std::basic_string<TChar, U, V>& s)
    {
        return PushBack(s.data(), (int)s.size());
    }

    template<class U>
    EckInline CStringT& PushBack(std::basic_string_view<TChar, U> sv)
    {
        return PushBack(sv.data(), (int)sv.size());
    }

    EckInline CStringT& PushBackChar(TChar ch)
    {
        ReSizeExtra(Size() + 1);
        *(Data() + Size() - 1) = ch;
        return *this;
    }

    EckInline TPointer PushBackNoExtra(int cch)
    {
        EckAssert(cch >= 0);
        ReSize(Size() + cch);
        return Data() + Size() - cch;
    }

    EckInline CStringT& operator+=(TConstPointer psz)
    {
        PushBack(psz);
        return *this;
    }

    EckInline CStringT& operator+=(const CStringT& x)
    {
        PushBack(x.Data(), x.Size());
        return *this;
    }

    template<class U, class V>
    EckInline CStringT& operator+=(const std::basic_string<TChar, U, V>& x)
    {
        PushBack(x.data(), (int)x.size());
        return *this;
    }

    template<class U>
    EckInline CStringT& operator+=(std::basic_string_view<TChar, U> x)
    {
        PushBack(x.data(), (int)x.size());
        return *this;
    }

    EckInline CStringT& operator+=(TChar ch)
    {
        PushBackChar(ch);
        return *this;
    }

    EckInline CStringT& PopBack(int cch = 1) noexcept
    {
        EckAssert(Size() >= cch && cch >= 0);
        if (!cch)
            return *this;
        m_cchText -= cch;
        *(Data() + Size()) = 0;
        return *this;
    }

    // 返回实际复制的字符数
    EckInline int CopyTo(_Out_writes_z_(cchMax) TPointer pszDst, int cchMax) const noexcept
    {
        if (cchMax > Size())
            cchMax = Size();
        else
        {
            if (--cchMax < 0)
                return 0;
        }
        TcsCopyLengthEnd(pszDst, Data(), cchMax);
        return cchMax;
    }
private:
    void ReserveReal(int cch)
    {
        if (m_cchCapacity >= cch)
            return;
        if (IsLocal() && cch <= LocalBufferSize)
            return;
        const auto pOld = IsLocal() ? m_szLocal : m_pszText;
        if constexpr (sizeof(TChar) == 1)
            cch += (cch & 1);
        if (cch == LocalBufferSize)
            cch += 2;
        const auto pNew = m_Alloc.allocate(cch);
        if (pOld)
        {
            TcsCopyLength(pNew, pOld, m_cchText + 1);// 多拷一个结尾NULL
            if (!IsLocal())
                m_Alloc.deallocate(pOld, m_cchCapacity);
        }
        else
            *pNew = 0;
        m_pszText = pNew;
        m_cchCapacity = cch;
    }
public:
    EckInline void Reserve(int cch) { ReserveReal(cch + 1); }

    void ReSize(int cch)
    {
        EckAssert(cch >= 0);
        ReserveReal(cch + 1);
        m_cchText = cch;
        *(Data() + cch) = 0;
    }

    void ReSizeExtra(int cch)
    {
        EckAssert(cch >= 0);
        if (m_cchCapacity < cch + 1)
            ReserveReal(TAllocatorTraits::MakeCapacity(cch + 1));
        m_cchText = cch;
        *(Data() + cch) = 0;
    }

    EckInline int ReCalculateLength(int pos = 0) noexcept
    {
        EckAssert(pos >= 0 && pos < Size());
        return m_cchText = (int)TcsLength(Data() + pos) + pos;
    }

    /// <summary>
    /// 替换
    /// </summary>
    /// <param name="posStart">替换位置</param>
    /// <param name="cchReplacing">替换长度</param>
    /// <param name="pszNew">用作替换的字符串指针</param>
    /// <param name="cchNew">用作替换的字符串长度</param>
    void Replace(int posStart, int cchReplacing, TConstPointer pszNew, int cchNew)
    {
        EckAssert(pszNew ? true : cchNew == 0);
        if (cchNew < 0)
            cchNew = (int)TcsLength(pszNew);
        const int cchOrg = Size();
        if (cchNew == cchReplacing)
        {
            TcsMoveLength(Data() + posStart, pszNew, cchNew);
            return;
        }
        const int cchAfter = Size() + cchNew - cchReplacing;
        Reserve(cchAfter);
        TcsMoveLength(
            Data() + posStart + cchNew,
            Data() + posStart + cchReplacing,
            cchOrg - posStart - cchReplacing);
        if (pszNew)
            TcsCopyLength(Data() + posStart, pszNew, cchNew);
        ReSize(cchAfter);
    }

    template<class U>
    EckInline void Replace(
        int posStart,
        int cchReplacing,
        std::basic_string_view<TChar, U> svNew)
    {
        Replace(posStart, cchReplacing, svNew.data(), (int)svNew.size());
    }

    /// <summary>
    /// 子文本替换
    /// </summary>
    /// <param name="pszReplaced">被替换的字符串指针</param>
    /// <param name="cchReplaced">被替换的字符串长度</param>
    /// <param name="pszSrc">用作替换的字符串指针</param>
    /// <param name="cchSrc">用作替换的字符串长度</param>
    /// <param name="posStart">起始位置</param>
    /// <param name="cReplacing">替换进行的次数，0为执行所有替换</param>
    void ReplaceSubString(
        TConstPointer pszReplaced, int cchReplaced,
        TConstPointer pszSrc, int cchSrc,
        int posStart = 0, int cReplacing = 0)
    {
        EckAssert(pszReplaced);
        EckAssert(pszSrc ? true : cchSrc == 0);
        if (cchReplaced < 0)
            cchReplaced = (int)TcsLength(pszReplaced);
        if (cchSrc < 0)
            cchSrc = (int)TcsLength(pszSrc);
        if (!cchReplaced)
            return;
        int pos = posStart;
        for (int c = 1;; ++c)
        {
            pos = FindStringLength(Data(), Size(), pszReplaced, cchReplaced, pos);
            if (pos < 0)
                break;
            Replace(pos, cchReplaced, pszSrc, cchSrc);
            pos += cchSrc;
            if (c == cReplacing)
                break;
        }
    }

    template<class U, class V>
    EckInline void ReplaceSubString(
        std::basic_string_view<TChar, U> svReplaced,
        std::basic_string_view<TChar, V> svSrc,
        int posStart = 0,
        int cReplacing = 0)
    {
        ReplaceSubString(svReplaced.data(), (int)svReplaced.size(),
            svSrc.data(), (int)svSrc.size(), posStart, cReplacing);
    }

    EckInline void MakeSpace(int cch, int posStart = 0)
    {
        ReSize(posStart + cch);
        TcsSet(Data() + posStart, (TChar)' ', cch);
    }

    void MakeRepeatedSequence(
        int cCount,
        _In_NLS_string_(cchText) TConstPointer pszText,
        int cchText = -1,
        int posStart = 0)
    {
        EckAssert(pszText);
        if (cchText < 0)
            cchText = (int)TcsLength(pszText);
        ReSize(posStart + cchText * cCount);
        auto pszCurr = Data() + posStart;
        for (int i = 0; i < cCount; ++i, pszCurr += cchText)
            TcsCopyLength(pszCurr, pszText, cchText);
        *(Data() + Size()) = 0;
    }
    template<class U>
    EckInline void MakeRepeatedSequence(
        int cCount,
        std::basic_string_view<TChar, U> svText,
        int posStart = 0)
    {
        MakeRepeatedSequence(cCount, svText.data(), (int)svText.size(), posStart);
    }

    EckInlineCe void Clear() noexcept
    {
        m_cchText = 0;
        if (Data())
            *Data() = 0;
    }

    EckInline void Insert(int pos, TConstPointer pszText, int cchText = -1)
    {
        EckAssert(pos <= Size() && pos >= 0);
        EckAssert(pszText ? true : (cchText == 0));
        if (cchText < 0)
            cchText = (int)TcsLength(pszText);
        ReSizeExtra(Size() + cchText);
        TcsMoveLengthEnd(
            Data() + pos + cchText,
            Data() + pos,
            Size() - cchText - pos);
        TcsCopyLength(Data() + pos, pszText, cchText);
    }

    template<class U, class V>
    EckInline void Insert(int pos, const CStringT<TChar, U, V>& rs)
    {
        Insert(pos, rs.Data(), rs.Size());
    }

    template<class U, class V>
    EckInline void Insert(int pos, const std::basic_string<TChar, U, V>& s)
    {
        Insert(pos, s.data(), (int)s.size());
    }

    template<class U>
    EckInline void Insert(int pos, std::basic_string_view<TChar, U> sv)
    {
        Insert(pos, sv.data(), (int)sv.size());
    }

    EckInline TPointer Insert(int pos, int cchText)
    {
        EckAssert(pos <= Size() && pos >= 0);
        ReSizeExtra(Size() + cchText);
        TcsMoveLengthEnd(
            Data() + pos + cchText,
            Data() + pos,
            Size() - cchText - pos);
        return Data() + pos;
    }

    EckInline void InsertChar(int pos, TChar ch)
    {
        EckAssert(pos <= Size() && pos >= 0);
        ReSizeExtra(Size() + 1);
        TcsMoveLengthEnd(
            Data() + pos + 1,
            Data() + pos,
            Size() - 1 - pos);
        *(Data() + pos) = ch;
    }

    EckInline void Erase(int pos, int cch = 1) noexcept
    {
        EckAssert(Size() >= pos + cch);
        TcsMoveLengthEnd(
            Data() + pos,
            Data() + pos + cch,
            Size() - pos - cch);
        m_cchText -= cch;
    }

    void ShrinkToFit()
    {
        if (IsLocal())
            return;
        EckAssert(m_cchCapacity >= m_cchText + 1);
        if (m_cchCapacity == m_cchText + 1)
            return;
        const auto pOld = m_pszText;
        const auto cchText = m_cchText;
        if (cchText + 1 <= LocalBufferSize)
        {
            TcsCopyLength(m_szLocal, pOld, cchText + 1);
            m_Alloc.deallocate(pOld, m_cchCapacity);
            m_cchCapacity = LocalBufferSize;
            return;
        }
        const auto pNew = m_Alloc.allocate(cchText + 1);
        TcsCopyLength(pNew, pOld, cchText + 1);
        m_Alloc.deallocate(pOld, m_cchCapacity);
        m_pszText = pNew;
        m_cchCapacity = cchText + 1;
    }

    void ExtendToCapacity() noexcept
    {
        if (Capacity())
        {
            m_cchText = Capacity() - 1;
            *(Data() + Size()) = 0;
        }
    }

    int Format(_Printf_format_string_ TConstPointer pszFmt, ...)
    {
        va_list vl;
        va_start(vl, pszFmt);
        const int cch = FormatV(pszFmt, vl);
        va_end(vl);
        return cch;
    }

    int FormatV(_Printf_format_string_ TConstPointer pszFmt, va_list vl)
    {
        constexpr int BufferSize = 128;
        TChar szProbe[BufferSize];
        va_list vl1;
        va_copy(vl1, vl);
        const int cch = TCharTraits::FormatV(szProbe, BufferSize, pszFmt, vl1);
        va_end(vl1);
        if (cch < 0)
            return 0;
        if (cch == 0)
        {
            Clear();
            return 0;
        }
        if (cch < BufferSize)
        {
            Assign(szProbe, cch);
            return cch;
        }
        ReSizeExtra(cch);
        va_list vl2;
        va_copy(vl2, vl);
        TCharTraits::FormatV(Data(), cch + 1, pszFmt, vl2);
        va_end(vl2);
        return cch;
    }

    int PushBackFormat(_Printf_format_string_ TConstPointer pszFmt, ...)
    {
        va_list vl;
        va_start(vl, pszFmt);
        const int cch = PushBackFormatV(pszFmt, vl);
        va_end(vl);
        return cch;
    }

    int PushBackFormatV(_Printf_format_string_ TConstPointer pszFmt, va_list vl)
    {
        constexpr int BufferSize = 128;
        TChar szProbe[BufferSize];
        va_list vl1;
        va_copy(vl1, vl);
        const int cch = TCharTraits::FormatV(szProbe, BufferSize, pszFmt, vl1);
        va_end(vl1);
        if (cch <= 0)
            return 0;
        if (cch < BufferSize)
        {
            PushBack(szProbe, cch);
            return cch;
        }
        ReSizeExtra(Size() + cch);
        va_list vl2;
        va_copy(vl2, vl);
        TCharTraits::FormatV(Data() + Size() - cch, cch + 1, pszFmt, vl2);
        va_end(vl2);
        return cch;
    }

    // 取BSTR。
    // 调用方负责对返回值使用SysFreeString解分配
    EckInlineNd BSTR ToBSTR() const noexcept
    {
        if constexpr (std::is_same_v<TChar, WCHAR>)
            return SysAllocStringLen(Data(), Size());
        else
        {
            const auto cch = MultiByteToWideChar(
                CP_ACP, MB_PRECOMPOSED, Data(), Size(), nullptr, 0);
            if (cch > 0)
            {
                const auto bstr = SysAllocStringLen(nullptr, cch);
                MultiByteToWideChar(
                    CP_ACP, MB_PRECOMPOSED, Data(), Size(), bstr, cch);
                return bstr;
            }
            return SysAllocStringLen(nullptr, 0);
        }
    }

    template<class TTraits = std::char_traits<TChar>, class TAllocator1 = std::allocator<TChar>>
    EckInlineNd auto ToStdString() const
    {
        return std::basic_string<TChar, TTraits, TAllocator1>{ Data(), (size_t)Size() };
    }

    EckInlineNdCe auto ToStringView() const noexcept
    {
        return std::basic_string_view<TChar>{ Data(), (size_t)Size() };
    }

    EckInlineNdCe auto ToSpan() const noexcept
    {
        return std::span<const TChar>{ Data(), (size_t)Size() };
    }
    EckInlineNdCe auto ToSpan() noexcept
    {
        return std::span<TChar>{ Data(), (size_t)Size() };
    }

    EckInlineNdCe TNtString ToNtStringWritable() noexcept
    {
        return TNtString{ (USHORT)ByteSizePure(), (USHORT)ByteCapacity(), Data() };
    }
    EckInlineNdCe TNtString ToNtString() const noexcept
    {
        return TNtString{ (USHORT)ByteSizePure(), (USHORT)ByteSize(), (TPointer)Data() };
    }

    EckInlineNdCe RTL_UNICODE_STRING_BUFFER ToNtStringBuffer() noexcept
    {
        if constexpr (std::is_same_v<TChar, WCHAR>)
            return
        {
            .String = ToNtString(),
            .ByteBuffer = {
                .Buffer = (PUCHAR)Data(),
                .Size = ByteCapacity()
            },
        };
        else
            return {};
    }

    EckInlineNd int Find(TConstPointer pszSub, int cchSub = -1, int posStart = 0) const noexcept
    {
        if (cchSub < 0)
            cchSub = (int)TcsLength(pszSub);
        return FindStringLength(Data(), Size(), pszSub, cchSub, posStart);
    }
    template<class U, class V>
    EckInlineNd int Find(const CStringT<TChar, U, V>& rs, int posStart = 0) const noexcept
    {
        return Find(rs.Data(), rs.Size(), posStart);
    }
    template<class U, class V>
    EckInlineNd int Find(const std::basic_string<TChar, U, V>& s, int posStart = 0) const noexcept
    {
        return Find(s.data(), (int)s.size(), posStart);
    }
    template<class U>
    EckInlineNd int Find(std::basic_string_view<TChar, U> sv, int posStart = 0) const noexcept
    {
        return Find(sv.data(), (int)sv.size(), posStart);
    }

    EckInlineNd int FindI(TConstPointer pszSub, int cchSub = -1, int posStart = 0) const noexcept
    {
        if (cchSub < 0)
            cchSub = (int)TcsLength(pszSub);
        return FindStringLengthI(Data(), Size(), pszSub, cchSub, posStart);
    }
    template<class U, class V>
    EckInlineNd int FindI(const CStringT<TChar, U, V>& rs, int posStart = 0) const noexcept
    {
        return FindI(rs.Data(), rs.Size(), posStart);
    }
    template<class U, class V>
    EckInlineNd int FindI(const std::basic_string<TChar, U, V>& s, int posStart = 0) const noexcept
    {
        return FindI(s.data(), (int)s.size(), posStart);
    }
    template<class U>
    EckInlineNd int FindI(std::basic_string_view<TChar, U> sv, int posStart = 0) const noexcept
    {
        return FindI(sv.data(), (int)sv.size(), posStart);
    }

    EckInlineNd int RFind(TConstPointer pszSub, int cchSub = -1, int posStart = -1) const noexcept
    {
        if (cchSub < 0)
            cchSub = (int)TcsLength(pszSub);
        return RFindString(Data(), Size(), pszSub, cchSub, posStart);
    }
    template<class U, class V>
    EckInlineNd int RFind(const CStringT<TChar, U, V>& rs, int posStart = -1) const noexcept
    {
        return RFind(rs.Data(), rs.Size(), posStart);
    }
    template<class U, class V>
    EckInlineNd int RFind(const std::basic_string<TChar, U, V>& s, int posStart = -1) const noexcept
    {
        return RFind(s.data(), (int)s.size(), posStart);
    }
    template<class U>
    EckInlineNd int RFind(std::basic_string_view<TChar, U> sv, int posStart = -1) const noexcept
    {
        return RFind(sv.data(), (int)sv.size(), posStart);
    }

    EckInlineNd int RFindI(TConstPointer pszSub, int cchSub = -1, int posStart = -1) const noexcept
    {
        if (cchSub < 0)
            cchSub = (int)TcsLength(pszSub);
        return RFindStringI(Data(), Size(), pszSub, cchSub, posStart);
    }
    template<class U, class V>
    EckInlineNd int RFindI(const CStringT<TChar, U, V>& rs, int posStart = -1) const noexcept
    {
        return RFindI(rs.Data(), rs.Size(), posStart);
    }
    template<class U, class V>
    EckInlineNd int RFindI(const std::basic_string<TChar, U, V>& s, int posStart = -1) const noexcept
    {
        return RFindI(s.data(), (int)s.size(), posStart);
    }
    template<class U>
    EckInlineNd int RFindI(std::basic_string_view<TChar, U> sv, int posStart = -1) const noexcept
    {
        return RFindI(sv.data(), (int)sv.size(), posStart);
    }

    EckInlineNd int FindChar(TChar ch, int posStart = 0) const noexcept
    {
        if (IsEmpty())
            return -1;
        return FindCharLength(Data(), Size(), ch, posStart);
    }
    EckInlineNd int RFindChar(TChar ch, int posStart = -1) const noexcept
    {
        if (IsEmpty())
            return -1;
        return RFindCharLength(Data(), Size(), ch, posStart);
    }

    EckInlineNd int FindFirstOf(TConstPointer pszChars, int cchChars = -1, int posStart = 0) const noexcept
    {
        if (cchChars < 0)
            cchChars = (int)TcsLength(pszChars);
        return FindCharFirstOf(Data(), Size(), pszChars, cchChars, posStart);
    }
    EckInlineNd int FindFirstNotOf(TConstPointer pszChars, int cchChars = -1, int posStart = 0) const noexcept
    {
        if (cchChars < 0)
            cchChars = (int)TcsLength(pszChars);
        return FindCharFirstNotOf(Data(), Size(), pszChars, cchChars, posStart);
    }
    EckInlineNd int FindLastOf(TConstPointer pszChars, int cchChars = -1, int posStart = -1) const noexcept
    {
        if (cchChars < 0)
            cchChars = (int)TcsLength(pszChars);
        return FindCharLastOf(Data(), Size(), pszChars, cchChars, posStart);
    }
    EckInlineNd int FindLastNotOf(TConstPointer pszChars, int cchChars = -1, int posStart = -1) const noexcept
    {
        if (cchChars < 0)
            cchChars = (int)TcsLength(pszChars);
        return FindCharLastNotOf(Data(), Size(), pszChars, cchChars, posStart);
    }

    void TrimLeft() noexcept
    {
        if (IsEmpty())
            return;
        const auto pszBegin = TrimStringLeft(Data(), Size());
        const int cchNew = Size() - int(pszBegin - Data());
        TcsMoveLength(Data(), pszBegin, cchNew);
        ReSize(cchNew);
    }
    void TrimRight() noexcept
    {
        if (IsEmpty())
            return;
        const auto pszEnd = TrimStringRight(Data(), Size());
        ReSize(int(pszEnd - Data()));
    }
    void TrimLeftRight() noexcept
    {
        if (IsEmpty())
            return;
        const auto pszBegin = TrimStringLeft(Data(), Size());
        const auto pszEnd = TrimStringRight(Data(), Size());
        if (pszEnd < pszBegin)
            Clear();
        else
        {
            const int cchNew = int(pszEnd - pszBegin);
            TcsMoveLength(Data(), pszBegin, cchNew);
            ReSize(cchNew);
        }
    }
    void TrimAll() noexcept
    {
        if (IsEmpty())
            return;
        const auto pData = Data();
        TPointer p0, p1{ pData }, pCurr{ pData };
        EckLoop()
        {
            if constexpr (std::is_same_v<TChar, WCHAR>)
                p0 = TcsCharFirstNotOf(p1, Size() - (p1 - pData), EckArgString(SpaceCharsW));
            else
                p0 = TcsCharFirstNotOf(p1, Size() - (p1 - pData), EckArgString(SpaceCharsA));
            if (!p0)
                break;
            if constexpr (std::is_same_v<TChar, WCHAR>)
                p1 = TcsCharFirstOf(p0, Size() - (p0 - pData), EckArgString(SpaceCharsW));
            else
                p1 = TcsCharFirstOf(p0, Size() - (p0 - pData), EckArgString(SpaceCharsA));
            if (!p1)
                p1 = pData + Size();
            TcsMoveLength(pCurr, p0, p1 - p0);
            pCurr += (p1 - p0);
        }
        ReSize(int(pCurr - pData));
    }

    [[nodiscard]] bool IsStartWith(TConstPointer psz, int cch = -1) const noexcept
    {
        if (cch < 0)
            cch = (int)TcsLength(psz);
        if (cch == 0 || Size() < cch)
            return false;
        return TcsEqualLength(Data(), psz, cch);
    }
    template<class U>
    EckInlineNd bool IsStartWith(std::basic_string_view<TChar, U> sv) const noexcept
    {
        return IsStartWith(sv.data(), (int)sv.size());
    }
    [[nodiscard]] bool IsStartWithI(TConstPointer psz, int cch = -1) const noexcept
    {
        if (cch < 0)
            cch = (int)TcsLength(psz);
        if (cch == 0 || Size() < cch)
            return false;
        return TcsEqualLengthI(Data(), psz, cch);
    }
    template<class U>
    EckInlineNd bool IsStartWithI(std::basic_string_view<TChar, U> sv) const noexcept
    {
        return IsStartWithI(sv.data(), (int)sv.size());
    }

    [[nodiscard]] bool IsEndWith(TConstPointer psz, int cch = -1) const noexcept
    {
        if (cch < 0)
            cch = (int)TcsLength(psz);
        if (cch == 0 || Size() < cch)
            return false;
        return TcsEqualLength(Data() + Size() - cch, psz, cch);
    }
    template<class U>
    EckInlineNd bool IsEndWith(std::basic_string_view<TChar, U> sv) const noexcept
    {
        return IsEndWith(sv.data(), (int)sv.size());
    }
    [[nodiscard]] bool IsEndWithI(TConstPointer psz, int cch = -1) const noexcept
    {
        if (cch < 0)
            cch = (int)TcsLength(psz);
        if (cch == 0 || Size() < cch)
            return false;
        return TcsEqualLengthI(Data() + Size() - cch, psz, cch);
    }
    template<class U>
    EckInlineNd bool IsEndWithI(std::basic_string_view<TChar, U> sv) const noexcept
    {
        return IsEndWithI(sv.data(), (int)sv.size());
    }

    EckInlineNd CStringT SubString(int posStart, int cch) const
    {
        EckAssert(posStart >= 0 && posStart < Size());
        if (cch < 0)
            cch = Size() - posStart;
        EckAssert(cch != 0 && posStart + cch <= Size());
        return CStringT(Data() + posStart, cch);
    }
    EckInlineNd auto SubStringView(int posStart, int cch) const noexcept
    {
        EckAssert(posStart >= 0 && posStart < Size());
        if (cch < 0)
            cch = Size() - posStart;
        EckAssert(cch != 0 && posStart + cch <= Size());
        return std::basic_string_view<TChar>(Data() + posStart, cch);
    }
    EckInlineNd auto SubSpan(int posStart, int cch) const noexcept
    {
        EckAssert(posStart >= 0 && posStart < Size());
        if (cch < 0)
            cch = Size() - posStart;
        EckAssert(cch != 0 && posStart + cch <= Size());
        return std::span<const TChar>(Data() + posStart, cch);
    }
    EckInlineNd auto SubSpan(int posStart, int cch) noexcept
    {
        EckAssert(posStart >= 0 && posStart < Size());
        if (cch < 0)
            cch = Size() - posStart;
        EckAssert(cch != 0 && posStart + cch <= Size());
        return std::span<TChar>(Data() + posStart, cch);
    }

    EckInline void ToLower() noexcept
    {
        const auto pEnd = Data() + Size();
        for (auto p = Data(); p < pEnd; ++p)
            *p = TchToLower(*p);
    }
    EckInline void ToUpper() noexcept
    {
        const auto pEnd = Data() + Size();
        for (auto p = Data(); p < pEnd; ++p)
            *p = TchToUpper(*p);
    }

    EckInline int Compare(TConstPointer psz, int cch = -1) const noexcept
    {
        if (cch < 0)
            cch = (int)TcsLength(psz);
        return TcsCompareLength2(Data(), Size(), psz, cch);
    }
    template<class U, class V>
    EckInline int Compare(const CStringT<TChar, U, V>& rs) const noexcept
    {
        return Compare(rs.Data(), rs.Size());
    }
    template<class U, class V>
    EckInline int Compare(const std::basic_string<TChar, U, V>& s) const noexcept
    {
        return Compare(s.data(), (int)s.size());
    }
    template<class U>
    EckInline int Compare(std::basic_string_view<TChar, U> sv) const noexcept
    {
        return Compare(sv.data(), (int)sv.size());
    }
    EckInline int CompareI(TConstPointer psz, int cch = -1) const noexcept
    {
        if (cch < 0)
            cch = (int)TcsLength(psz);
        return TcsCompareLength2I(Data(), Size(), psz, cch);
    }
    template<class U, class V>
    EckInline int CompareI(const CStringT<TChar, U, V>& rs) const noexcept
    {
        return CompareI(rs.Data(), rs.Size());
    }
    template<class U, class V>
    EckInline int CompareI(const std::basic_string<TChar, U, V>& s) const noexcept
    {
        return CompareI(s.data(), (int)s.size());
    }
    template<class U>
    EckInline int CompareI(std::basic_string_view<TChar, U> sv) const noexcept
    {
        return CompareI(sv.data(), (int)sv.size());
    }

    template<CcpIntegerOrEnumeration T>
    TcvResult PushBackNumber(
        T x,
        int iRadix = 10,
        bool bUpperCase = false,
        int cchFillTo = 0,
        TChar chFill = ' ') noexcept
    {
        using TInt = UnderlyingType_T<T>;
        const auto cchBuf = TcvIntBufferSize<TInt>(iRadix, cchFillTo);
        const auto p = PushBackNoExtra((int)cchBuf);
        const auto r = TcvFromInt(p, cchBuf, (TInt)x,
            iRadix, bUpperCase, cchFillTo, chFill);
        ReSize(int(r.pEnd - Data()));
        return r.eResult;
    }
    template<std::floating_point T>
    TcvResult PushBackNumber(
        T x,
        int iPrecision = 6,
        TcvFloatFormat eFmt = TcvFloatFormat::General) noexcept
    {
        const auto cchOld = Size();
        int cchBuf = 24;
        PushBackNoExtra(cchBuf);
        EckLoop()
        {
            const auto r = TcvFromFloat(Data() + cchOld, cchBuf, x,
                eFmt, iPrecision);
            if (r.eResult == TcvResult::Ok)
            {
                ReSize(int(r.pEnd - Data()));
                break;
            }
            else if (r.eResult == TcvResult::BufferTooSmall)
            {
                cchBuf = cchBuf * 3 / 2;
                PushBack(cchBuf);
            }
            else
            {
                ReSize(cchOld);
                return r.eResult;
            }
        }
        return TcvResult::Ok;
    }

    // 返回文件名的位置，注意：若分隔符在开头则返回-1
    EckInlineNd int PazFindFileName() const noexcept
    {
        return eck::PazFindFileName(Data(), Size());
    }

    bool PazRemoveFileName() noexcept
    {
        const auto pos = PazFindFileName();
        if (pos < 0)
            return false;
        EckAssert(pos >= 1);
        ReSize(pos - 1);
        return true;
    }

    bool PazRenameFileName(TConstPointer pszNewName, int cchNewName = -1)
    {
        const auto pos = PazFindFileName();
        if (pos < 0)
            return false;
        if (cchNewName < 0)
            cchNewName = (int)TcsLength(pszNewName);
        ReSize(pos + cchNewName);
        TcsCopyLength(Data() + pos, pszNewName, cchNewName);
        return true;
    }
    bool PazRenameFileName(std::basic_string_view<TChar> svNewName)
    {
        return PazRenameFileName(svNewName.data(), (int)svNewName.size());
    }

    EckInlineNd int PazFindExtension() const noexcept
    {
        return eck::PazFindExtension(Data(), Size());
    }

    bool PazRemoveExtension() noexcept
    {
        const auto pos = PazFindExtension();
        if (pos < 0)
            return false;
        ReSize(pos);
        return true;
    }

    void PazRenameExtension(TConstPointer pszNewExt, int cchNewExt = -1)
    {
        const auto pos = PazFindExtension();
        if (pos < 0)
            PushBack(pszNewExt, cchNewExt);
        else
        {
            if (cchNewExt < 0)
                cchNewExt = (int)TcsLength(pszNewExt);
            ReSize(pos + cchNewExt);
            TcsCopyLength(Data() + pos, pszNewExt, cchNewExt);
        }
    }
    void PazRenameExtension(std::basic_string_view<TChar> svNewExt)
    {
        PazRenameExtension(svNewExt.data(), (int)svNewExt.size());
    }

    // 如果没有反斜杠，则在末尾添加。返回值指示操作前是否已有反斜杠
    bool PazAddBackslash()
    {
        if (IsEmpty())
            return false;
        if (Back() == '\\' || Back() == '/')
            return true;
        PushBackChar('\\');
        return false;
    }
    // 去掉末尾的反斜杠
    bool PazRemoveBackslash() noexcept
    {
        if (IsEmpty())
            return false;
        if (Back() == '\\' || Back() == '/')
        {
            PopBack();
            return true;
        }
        return false;
    }
    // 将所有斜杠替换为反斜杠
    void PazConvertToBackslash() noexcept
    {
        for (auto& ch : *this)
            if (ch == '/')
                ch = '\\';
    }
    // 将所有反斜杠替换为斜杠
    void PazConvertToSlash() noexcept
    {
        for (auto& ch : *this)
            if (ch == '\\')
                ch = '/';
    }

    HRESULT PazParseCommandLine(
        _Out_ TConstPointer& pszFile,
        _Out_ int& cchFile,
        _Out_ TConstPointer& pszParam,
        _Out_ int& cchParam) const noexcept
    {
        return eck::PazParseCommandLine(Data(), Size(), pszFile, cchFile, pszParam, cchParam);
    }
    template<class U, class V>
    HRESULT PazParseCommandLine(
        Eck_Out_buffer_ std::basic_string_view<TChar, U>& svFile,
        Eck_Out_buffer_ std::basic_string_view<TChar, V>& svParam) const noexcept
    {
        return eck::PazParseCommandLine(ToStringView(), svFile, svParam);
    }

    HRESULT PazParseCommandLineAndCut(
        _Out_ TPointer& pszFile,
        _Out_ int& cchFile,
        _Out_ TPointer& pszParam,
        _Out_ int& cchParam) noexcept
    {
        return eck::PazParseCommandLineAndCut(Data(), Size(), pszFile, cchFile, pszParam, cchParam);
    }
    template<class U, class V>
    HRESULT PazParseCommandLineAndCut(
        _Out_ std::basic_string_view<TChar, U>& svFile,
        _Out_ std::basic_string_view<TChar, V>& svParam) noexcept
    {
        return eck::PazParseCommandLineAndCut(Data(), Size(), svFile, svParam);
    }


    void PazFindFileName(
        bool bKeepExtension,
        _Out_ int& pos0,
        _Out_ int& pos1) const noexcept
    {
        pos0 = PazFindFileName();
        if (bKeepExtension)
            pos1 = Size();
        else if ((pos1 = PazFindExtension()) < 0)
            pos1 = Size();
        if (pos0 < 0 || pos1 < 0 || pos1 <= pos0)
            pos0 = pos1 = -1;
    }

    bool PazTrimToFileName(bool bKeepExtension = false) noexcept
    {
        int pos0, pos1;
        PazFindFileName(bKeepExtension, pos0, pos1);
        if (pos0 < 0)
            return false;
        TcsMoveLength(Data(), Data() + pos0, pos1 - pos0);
        ReSize(pos1 - pos0);
        return true;
    }
    bool PazTrimToFileName(CStringT& rsFileName, bool bKeepExtension = false) const
    {
        int pos0, pos1;
        PazFindFileName(bKeepExtension, pos0, pos1);
        if (pos0 < 0)
            return false;
        const auto p = rsFileName.PushBackNoExtra(pos1 - pos0);
        TcsCopyLength(p, Data() + pos0, pos1 - pos0);
        return true;
    }

    void PazLegalize(TChar chReplace = '_', bool bReplaceDot = false) noexcept
    {
        eck::PazLegalizeLength(Data(), Size(), chReplace, bReplaceDot);
    }

    EckInlineNdCe TIterator begin() noexcept { return Data(); }
    EckInlineNdCe TIterator end() noexcept { return begin() + Size(); }
    EckInlineNdCe TConstIterator begin() const noexcept { return Data(); }
    EckInlineNdCe TConstIterator end() const noexcept { return begin() + Size(); }
    EckInlineNdCe TConstIterator cbegin() const noexcept { return begin(); }
    EckInlineNdCe TConstIterator cend() const noexcept { return end(); }
    EckInlineNdCe TReverseIterator rbegin() noexcept { return TReverseIterator(end()); }
    EckInlineNdCe TReverseIterator rend() noexcept { return TReverseIterator(begin()); }
    EckInlineNdCe TConstReverseIterator rbegin() const noexcept { return TConstReverseIterator(end()); }
    EckInlineNdCe TConstReverseIterator rend() const noexcept { return TConstReverseIterator(begin()); }
    EckInlineNdCe TConstReverseIterator crbegin() const noexcept { return rbegin(); }
    EckInlineNdCe TConstReverseIterator crend() const noexcept { return rend(); }
};

using CStringW = CStringT<WCHAR, CCharTraits<WCHAR>>;
using CStringA = CStringT<CHAR, CCharTraits<CHAR>>;

#pragma region Operator
template<class T, class U, class V>
EckInline CStringT<T, U, V> operator+(
    const CStringT<T, U, V>& rs1, const CStringT<T, U, V>& rs2)
{
    CStringT<T, U, V> x(rs1.Size() + rs2.Size());
    TcsCopyLength(x.Data(), rs1.Data(), rs1.Size());
    TcsCopyLengthEnd(x.Data() + rs1.Size(), rs2.Data(), rs2.Size());
    return x;
}
template<class T, class U, class V>
EckInline CStringT<T, U, V> operator+(
    const CStringT<T, U, V>& rs, const T* psz)
{
    const int cch = (psz ? (int)TcsLength(psz) : 0);
    CStringT<T, U, V> x(rs.Size() + cch);
    TcsCopyLength(x.Data(), rs.Data(), rs.Size());
    TcsCopyLengthEnd(x.Data() + rs.Size(), psz, cch);
    return x;
}

template<class T, class U, class V>
EckInlineNd bool operator==(const CStringT<T, U, V>& rs1, const T* psz2) noexcept
{
    if (rs1.IsEmpty())
        return !psz2;
    if (!psz2)
        return false;
    return TcsEqualLength2(rs1.Data(), rs1.Size(), psz2, (int)TcsLength(psz2));
}
template<class T, class U, class V>
EckInlineNd bool operator==(const T* psz2, const CStringT<T, U, V>& rs1) noexcept
{
    return operator==(rs1, psz2);
}

template<class T, class U, class V>
EckInlineNd std::strong_ordering operator<=>(
    const CStringT<T, U, V>& rs1, const T* psz2) noexcept
{
    if (rs1.IsEmpty())
        return psz2 ? std::strong_ordering::less : std::strong_ordering::equivalent;
    if (!psz2)
        return std::strong_ordering::greater;
    return TcsCompareLength2(rs1.Data(), rs1.Size(), psz2, (int)TcsLength(psz2)) <=> 0;
}
template<class T, class U, class V>
EckInlineNd std::strong_ordering operator<=>(
    const T* psz2, const CStringT<T, U, V>& rs1) noexcept
{
    if (!psz2)
        return rs1.IsEmpty() ? std::strong_ordering::equivalent : std::strong_ordering::less;
    if (rs1.IsEmpty())
        return std::strong_ordering::greater;
    return TcsCompareLength2(psz2, (int)TcsLength(psz2), rs1.Data(), rs1.Size()) <=> 0;
}

template<class T, class U, class V>
EckInlineNd bool operator==(
    const CStringT<T, U, V>& rs1, const CStringT<T, U, V>& rs2) noexcept
{
    return TcsEqualLength2(rs1.Data(), rs1.Size(), rs2.Data(), rs2.Size());
}

template<class T, class U, class V>
EckInlineNd std::strong_ordering operator<=>(
    const CStringT<T, U, V>& rs1, const CStringT<T, U, V>& rs2) noexcept
{
    return TcsCompareLength2(rs1.Data(), rs1.Size(), rs2.Data(), rs2.Size()) <=> 0;
}
#pragma endregion Operator

template<class U, class V>
EckInline void DbgPrint(const CStringT<WCHAR, U, V>& rs, bool bNewLine = true) noexcept
{
    OutputDebugStringW(rs.Data());
    if (bNewLine)
        OutputDebugStringW(L"\n");
}
template<class U, class V>
EckInline void DbgPrint(const CStringT<CHAR, U, V>& rs, bool bNewLine = true) noexcept
{
    OutputDebugStringA(rs.Data());
    if (bNewLine)
        OutputDebugStringA("\n");
}

template<std::integral T>
EckInlineNd CStringW ToString(T x,
    int iRadix = 10, bool bUpperCase = false) noexcept
{
    CStringW rs{};
    rs.PushBackNumber(x, iRadix, bUpperCase);
    return rs;
}
template<std::floating_point T>
EckInlineNd CStringW ToString(T x, int iPrecision = 6,
    TcvFloatFormat eFmt = TcvFloatFormat::General) noexcept
{
    CStringW rs{};
    rs.PushBackNumber(x, iPrecision, eFmt);
    return rs;
}


namespace Literals
{
    EckInline auto operator""_rs(PCWSTR psz, size_t cch) { return CStringW(psz, (int)cch); }
    EckInline auto operator""_rs(PCSTR psz, size_t cch) { return CStringA(psz, (int)cch); }
}

EckInlineNd void LcsToFullWidth(
    Eck_Append_buffer_ CStringW& rs,
    _In_NLS_string_(cch) PCWCH pszText,
    int cch = -1) noexcept
{
    // cch=-1 时 LCMapStringEx 返回的长度含终止符，因此写入后要回退掉多算的1个字符
    const int cchResult = LCMapStringEx(LOCALE_NAME_USER_DEFAULT, LCMAP_FULLWIDTH,
        pszText, cch, nullptr, 0, nullptr, nullptr, 0);
    if (cchResult <= 0)
        return;
    LCMapStringEx(LOCALE_NAME_USER_DEFAULT, LCMAP_FULLWIDTH,
        pszText, cch, rs.PushBack(cchResult), cchResult, nullptr, nullptr, 0);
    if (cch < 0)
        rs.PopBack();
}
EckInlineNd void LcsToHalfWidth(
    Eck_Append_buffer_ CStringW& rs,
    _In_NLS_string_(cch) PCWCH pszText,
    int cch = -1) noexcept
{
    const int cchResult = LCMapStringEx(LOCALE_NAME_USER_DEFAULT, LCMAP_HALFWIDTH,
        pszText, cch, nullptr, 0, nullptr, nullptr, 0);
    if (cchResult <= 0)
        return;
    LCMapStringEx(LOCALE_NAME_USER_DEFAULT, LCMAP_HALFWIDTH,
        pszText, cch, rs.PushBack(cchResult), cchResult, nullptr, nullptr, 0);
    if (cch < 0)
        rs.PopBack();
}

template<class TChar, class U, class V>
    requires (sizeof(TChar) == 1)
void EcdWideToMultiByte(
    CStringT<TChar, U, V>& rsResult,
    _In_NLS_string_(cch) PCWCH pszText,
    int cch = -1,
    UINT uCP = CP_ACP,
    UINT uFlags = WC_COMPOSITECHECK) noexcept
{
    int cchBuf = WideCharToMultiByte(uCP, uFlags,
        pszText, cch, nullptr, 0, nullptr, nullptr);
    if (!cchBuf)
        return;
    if (cch < 0)
        --cchBuf;
    WideCharToMultiByte(uCP, uFlags, pszText, cch,
        (PCH)rsResult.PushBackNoExtra(cchBuf), cchBuf, nullptr, nullptr);
}
template<class TTraits = CCharTraits<CHAR>, class TAllocator = TStringDefaultAllocator<CHAR>>
EckInlineNd auto EcdWideToMultiByte(
    _In_NLS_string_(cch) PCWCH pszText,
    int cch = -1,
    int uCP = CP_ACP) noexcept
{
    CStringT<CHAR, TTraits, TAllocator> rs{};
    EcdWideToMultiByte(rs, pszText, cch, uCP);
    return rs;
}

template<class TChar, class U, class V>
    requires (sizeof(TChar) == 2)
void EcdMultiByteToWide(
    CStringT<TChar, U, V>& rsResult,
    _In_NLS_string_(cch) PCCH pszText,
    int cch = -1,
    UINT uCP = CP_ACP,
    UINT uFlags = MB_PRECOMPOSED) noexcept
{
    int cchBuf = MultiByteToWideChar(uCP, uFlags,
        pszText, cch, nullptr, 0);
    if (!cchBuf)
        return;
    if (cch < 0)
        --cchBuf;
    MultiByteToWideChar(uCP, uFlags,
        pszText, cch, rsResult.PushBackNoExtra(cchBuf), cchBuf);
}
template<class TTraits = CCharTraits<WCHAR>, class TAllocator = TStringDefaultAllocator<WCHAR>>
EckInlineNd auto EcdMultiByteToWide(
    _In_NLS_string_(cch) PCCH pszText,
    int cch = -1,
    int uCP = CP_ACP) noexcept
{
    CStringT<WCHAR, TTraits, TAllocator> rs{};
    EcdMultiByteToWide(rs, pszText, cch, uCP);
    return rs;
}

inline [[nodiscard]] CStringW Format(PCWSTR pszFmt, ...)
{
    CStringW rs{};
    va_list vl;
    va_start(vl, pszFmt);
    rs.FormatV(pszFmt, vl);
    va_end(vl);
    return rs;
}
inline [[nodiscard]] CStringA Format(PCSTR pszFmt, ...)
{
    CStringA rs{};
    va_list vl;
    va_start(vl, pszFmt);
    rs.FormatV(pszFmt, vl);
    va_end(vl);
    return rs;
}
ECK_NAMESPACE_END

template<class T, class U, class V>
struct std::hash<::eck::CStringT<T, U, V>>
{
    EckInlineNdCe size_t operator()(
        const ::eck::CStringT<T, U, V>& rs) const noexcept
    {
        return ::eck::Fnv1aHash((::eck::PCBYTE)rs.Data(), rs.Size() * sizeof(T));
    }
};