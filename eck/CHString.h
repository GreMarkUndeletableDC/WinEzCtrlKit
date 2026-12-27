#pragma once
#include "ECK.h"

#include <winstring.h>

ECK_NAMESPACE_BEGIN
class CHString
{
private:
    HSTRING hs{};

    EckInline void Delete() noexcept
    {
        if (hs)
            WindowsDeleteString(hs);
    }
public:
    CHString() noexcept = default;

    explicit CHString(HSTRING x) noexcept
    {
        WindowsDuplicateString(x, &hs);
    }

    CHString(const CHString& x) noexcept
    {
        WindowsDuplicateString(x.hs, &hs);
    }
    constexpr CHString(CHString&& x) noexcept : hs{ x.hs }
    {
        x.hs = nullptr;
    }

    CHString(std::wstring_view x) noexcept
    {
        WindowsCreateString(x.data(), (UINT32)x.size(), &hs);
    }

    template<size_t N>
    CHString(const wchar_t(&x)[N]) noexcept
    {
        WindowsCreateString(x, UINT32(N - 1), &hs);
    }

    ~CHString() noexcept
    {
        Delete();
    }

    CHString& operator=(const CHString& x) noexcept
    {
        if (this != &x)
        {
            Delete();
            if (FAILED(WindowsDuplicateString(x.hs, &hs)))
                hs = nullptr;
        }
        return *this;
    }
    constexpr CHString& operator=(CHString&& x) noexcept
    {
        std::swap(hs, x.hs);
        return *this;
    }

    EckInline HRESULT Assign(std::wstring_view x) noexcept
    {
        Delete();
        return WindowsCreateString(x.data(), (UINT32)x.size(), &hs);
    }

    template<size_t N>
    EckInline HRESULT Assign(const wchar_t(&x)[N]) noexcept
    {
        Delete();
        return WindowsCreateString(x, UINT32(N - 1), &hs);
    }

    EckInlineNd UINT Size() const noexcept
    {
        UINT32 cch{};
        WindowsGetStringRawBuffer(hs, &cch);
        return cch;
    }

    EckInlineNdCe HSTRING Get() const noexcept { return hs; }

    EckInlineNd bool IsEmpty() const noexcept
    {
        return (bool)WindowsIsStringEmpty(hs);
    }

    EckInline void Clear() noexcept
    {
        Delete();
        hs = nullptr;
    }

    EckInline std::wstring_view Data() const noexcept
    {
        UINT32 cch{};
        const auto p = WindowsGetStringRawBuffer(hs, &cch);
        return { p, cch };
    }

    EckInline void Attach(HSTRING x) noexcept
    {
        Delete();
        hs = x;
    }
    EckInline HSTRING Detach() noexcept
    {
        HSTRING r{};
        std::swap(r, hs);
        return r;
    }
};

class CFastHString
{
private:
    HSTRING hs{};
    HSTRING_HEADER Header{};
public:
    CFastHString() noexcept = default;

    CFastHString(const CFastHString&) = delete;
    CFastHString& operator=(const CFastHString&) = delete;
    CFastHString(CFastHString&&) = delete;
    CFastHString& operator=(CFastHString&&) = delete;

    CFastHString(std::wstring_view x) noexcept
    {
        WindowsCreateStringReference(x.data(), (UINT32)x.size(), &Header, &hs);
    }

    template<size_t N>
    CFastHString(const wchar_t(&x)[N]) noexcept
    {
        WindowsCreateStringReference(x, UINT32(N - 1), &Header, &hs);
    }

    EckInline HRESULT Assign(std::wstring_view x) noexcept
    {
        return WindowsCreateStringReference(x.data(), (UINT32)x.size(), &Header, &hs);
    }

    template<size_t N>
    EckInline HRESULT Assign(const wchar_t(&x)[N]) noexcept
    {
        return WindowsCreateStringReference(x, UINT32(N - 1), &Header, &hs);
    }

    EckInlineNd UINT Size() const noexcept
    {
        UINT32 cch{};
        WindowsGetStringRawBuffer(hs, &cch);
        return cch;
    }

    EckInlineNdCe HSTRING Get() const noexcept { return hs; }

    EckInlineNd bool IsEmpty() const noexcept
    {
        return (bool)WindowsIsStringEmpty(hs);
    }

    EckInline void Clear() noexcept
    {
        hs = nullptr;
        Header = {};
    }

    EckInline std::wstring_view Data() const noexcept
    {
        UINT32 cch{};
        const auto p = WindowsGetStringRawBuffer(hs, &cch);
        return { p, cch };
    }
};
ECK_NAMESPACE_END