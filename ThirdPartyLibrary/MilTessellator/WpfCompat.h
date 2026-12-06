#pragma once

// Standalone compatibility layer for the line-only subset of dotnet/wpf at
// 4d8df4924e8be3d2279e022346649e8f862166ab (MIT; see LICENSE.TXT).
// Upstream: src/Microsoft.DotNet.Wpf/src/WpfGfx/core/geometry and common/shared/heap.h.
// The scanner retains its robust predicates and band triangulator, but omits WPF
// shape, Bezier, tracing, and renderer dependencies. Compile with precise FP and
// no floating-point contraction; RobustIntersections relies on IEEE binary64.

#ifndef NOMINMAX
#define NOMINMAX 1
#endif

#include <Windows.h>

#include <algorithm>
#include <cassert>
#include <cfloat>
#include <climits>
#include <cmath>
#include <deque>
#include <limits>
#include <numeric>
#include <utility>


#define ECK_MIL_TESS_NAMESPACE_BEGIN    namespace eck::Detail::MilTessellator {
#define ECK_MIL_TESS_NAMESPACE_END      }

ECK_MIL_TESS_NAMESPACE_BEGIN

#define Assert(expr)    assert(expr)
#define MIL_FORCEINLINE __forceinline
#define IFC(expr)       do { hr = (expr); if (FAILED(hr)) goto Cleanup; } while (0)
#define IFCOOM(expr)    do { if (!(expr)) { hr = E_OUTOFMEMORY; goto Cleanup; } } while (0)
#define RRETURN(hr)     return (hr)
#define THR(expr)       (expr)
#define Mil_Out_buffer_

static_assert(
    std::numeric_limits<double>::is_iec559&&
    std::numeric_limits<double>::digits == 53);

inline namespace HResult
{
    inline constexpr USHORT WGX_FACILITY = 1;

#undef ECK_TEMP
#define ECK_TEMP(Code) MAKE_HRESULT(0, WGX_FACILITY, Code) | (1 << 29);

    inline constexpr HRESULT WGXERR_SCANNER_FAILED = ECK_TEMP(1);
    inline constexpr HRESULT WGXERR_BADNUMBER = ECK_TEMP(2);
    inline constexpr HRESULT WGXERR_INPUT_INVALID = ECK_TEMP(3);
    inline constexpr HRESULT WGXERR_INPUT_EMPTY = ECK_TEMP(4);
    inline constexpr HRESULT WGXERR_INPUT_NO_LINES = ECK_TEMP(5);
    inline constexpr HRESULT WGXERR_INPUT_POINTER = ECK_TEMP(6);
    inline constexpr HRESULT WGXERR_BUILD_FAILED = ECK_TEMP(7);

#undef ECK_TEMP
}

using VertexId = UINT;
inline constexpr auto InvalidVertexId = std::numeric_limits<VertexId>::max();

using std::abs;
using std::max;
using std::min;

MIL_FORCEINLINE double RoundToGrid(double x) noexcept { return std::floor(x + 0.5); }

namespace MilFillMode { enum Enum { Alternate, Winding }; }
struct WorkspaceBounds { double left, top, right, bottom; };

using GpReal = double;

struct GpPointR
{
    GpReal X, Y;

    bool operator==(const GpPointR&) const = default;
    MIL_FORCEINLINE constexpr GpPointR operator+(const GpPointR& p) const noexcept
    {
        return { X + p.X, Y + p.Y };
    }
    MIL_FORCEINLINE constexpr GpPointR operator-(const GpPointR& p) const noexcept
    {
        return { X - p.X, Y - p.Y };
    }
    MIL_FORCEINLINE constexpr GpPointR operator*(double k) const noexcept
    {
        return { X * k, Y * k };
    }
    MIL_FORCEINLINE constexpr GpPointR operator/(double k) const noexcept
    {
        return { X / k, Y / k };
    }
};
MIL_FORCEINLINE constexpr double Determinant(const GpPointR& a, const GpPointR& b) noexcept
{
    return a.X * b.Y - a.Y * b.X;
}
MIL_FORCEINLINE constexpr double Cross(
    const GpPointR& a, const GpPointR& b, const GpPointR& c) noexcept
{
    return (b.X - a.X) * (c.Y - b.Y) - (b.Y - a.Y) * (c.X - b.X);
}
MIL_FORCEINLINE constexpr double Cross(const GpPointR& a, const GpPointR& b) noexcept
{
    return a.X * b.Y - a.Y * b.X;
}
MIL_FORCEINLINE constexpr double Dot(const GpPointR& a, const GpPointR& b) noexcept
{
    return a.X * b.X + a.Y * b.Y;
}
MIL_FORCEINLINE constexpr GpPointR Unit(GpPointR a) noexcept
{
    const auto length = std::hypot(a.X, a.Y);
    return length == 0 ? GpPointR{} : (a / length);
}

template<class T>
class TMemBlockBase
{
    std::deque<T> items_;
    std::vector<T*> free_;

public:
    HRESULT Allocate(T** item)
    {
        if (free_.empty())
            *item = &items_.emplace_back();
        else
        {
            *item = free_.back();
            free_.pop_back();
        }
        return S_OK;
    }

    void Free(T* item) { free_.push_back(item); }
};

struct GeometrySink
{
    virtual ~GeometrySink() = default;
    virtual HRESULT AddVertex(const GpPointR& point, VertexId* id) noexcept = 0;
    virtual GpPointR GetVertex(VertexId id) const noexcept = 0;
    virtual HRESULT AddTriangle(VertexId a, VertexId b, VertexId c) noexcept = 0;
};
ECK_MIL_TESS_NAMESPACE_END

#include "BaseTypes.h"