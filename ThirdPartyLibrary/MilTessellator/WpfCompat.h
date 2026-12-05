#pragma once

// Standalone compatibility layer for the line-only subset of dotnet/wpf at
// 4d8df4924e8be3d2279e022346649e8f862166ab (MIT; see LICENSE.TXT).
// Upstream: src/Microsoft.DotNet.Wpf/src/WpfGfx/core/geometry and common/shared/heap.h.
// The scanner retains its robust predicates and band triangulator, but omits WPF
// shape, Bezier, tracing, and renderer dependencies. Compile with precise FP and
// no floating-point contraction; RobustIntersections relies on IEEE binary64.

#include "WpfTessellator.h"

#include <algorithm>
#include <cassert>
#include <cfloat>
#include <climits>
#include <cmath>
#include <deque>
#include <limits>
#include <numeric>
#include <utility>

#define Assert(expr) assert(expr)
#ifndef C_ASSERT
#define C_ASSERT(expr) static_assert(expr)
#endif
#define MIL_FORCEINLINE inline
#define IFC(expr) do { hr = (expr); if (FAILED(hr)) goto Cleanup; } while (false)
#define IFCOOM(expr) do { if (!(expr)) { hr = E_OUTOFMEMORY; goto Cleanup; } } while (false)
#define RRETURN(hr) return (hr)
#define THR(expr) (expr)

ECK_MIL_TESS_NAMESPACE_BEGIN
static_assert(std::numeric_limits<double>::is_iec559&&
    std::numeric_limits<double>::digits == 53);

inline constexpr HRESULT WGXERR_SCANNER_FAILED = E_FAIL;
inline constexpr HRESULT WGXERR_BADNUMBER = E_INVALIDARG;

using GpReal = double;
using VertexId = UINT;
inline constexpr auto InvalidVertex = std::numeric_limits<VertexId>::max();

using std::abs;
using std::max;
using std::min;

inline double RoundToGrid(double x) noexcept { return std::floor(x + 0.5); }

namespace MilFillMode { enum Enum { Alternate, Winding }; }
struct WorkspaceBounds { double left, top, right, bottom; };
struct GpPointR
{
    double X, Y;
    bool operator==(const GpPointR&) const = default;
    GpPointR operator+(const GpPointR& p) const { return { X + p.X, Y + p.Y }; }
    GpPointR operator-(const GpPointR& p) const { return { X - p.X, Y - p.Y }; }
    GpPointR operator*(double k) const { return { X * k, Y * k }; }
};
inline double Determinant(const GpPointR& a, const GpPointR& b) noexcept
{ return a.X * b.Y - a.Y * b.X; }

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
    virtual HRESULT AddVertex(const GpPointR& point, VertexId* id) = 0;
    virtual GpPointR GetVertex(VertexId id) const = 0;
    virtual HRESULT AddTriangle(VertexId a, VertexId b, VertexId c) = 0;
};
ECK_MIL_TESS_NAMESPACE_END

#include "BaseTypes.h"