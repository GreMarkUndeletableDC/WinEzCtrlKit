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

    constexpr CHString(HSTRING x) noexcept : hs{ x } {}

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
            WindowsDuplicateString(x.hs, &hs);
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

    EckInline HRESULT AssignFast(std::wstring_view x, HSTRING_HEADER& Header) noexcept
    {
        Delete();
        return WindowsCreateStringReference(x.data(), (UINT32)x.size(), &Header, &hs);
    }
    template<size_t N>
    EckInline HRESULT AssignFast(const wchar_t(&x)[N], HSTRING_HEADER& Header) noexcept
    {
        Delete();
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
        Delete();
        hs = nullptr;
    }

    EckInline std::wstring_view Data() const noexcept
    {
        UINT32 cch{};
        const auto p = WindowsGetStringRawBuffer(hs, &cch);
        return { p, cch };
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

    EckInline std::wstring_view Data() const noexcept
    {
        UINT32 cch{};
        const auto p = WindowsGetStringRawBuffer(hs, &cch);
        return { p, cch };
    }
};
ECK_NAMESPACE_END