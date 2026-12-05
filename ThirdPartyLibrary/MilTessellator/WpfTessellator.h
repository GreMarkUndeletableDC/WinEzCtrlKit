#pragma once
#ifndef NOMINMAX
#define NOMINMAX 1
#endif

#include <Windows.h>

#include <span>
#include <vector>

#define ECK_MIL_TESS_NAMESPACE_BEGIN    namespace eck::Detail::MilTessellator {
#define ECK_MIL_TESS_NAMESPACE_END      }

ECK_MIL_TESS_NAMESPACE_BEGIN
using TIndex = UINT;

struct Point { double x, y; };

struct Mesh
{
    std::vector<Point> vertices;
    std::vector<TIndex> indices;
    std::vector<std::vector<TIndex>> contours;
};

// contourEnds holds exclusive offsets into points. All contours are implicitly closed.
// Triangle indices have positive XY orientation. Contours share the same vertex IDs,
// leave the fill on their left, and do not repeat the first ID at the end.
// The WPF scanner quantizes input onto a per-shape integer workspace. On failure out
// is unchanged; an empty fill succeeds and replaces out with an empty mesh.
HRESULT Tessellate(
    std::span<const Point> points,
    std::span<const TIndex> contourEnds,
    bool evenOdd,
    Mesh& out) noexcept;
ECK_MIL_TESS_NAMESPACE_END