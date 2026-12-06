#pragma once
#include "WpfCompat.h"

#include <span>
#include <vector>

ECK_MIL_TESS_NAMESPACE_BEGIN
struct Mesh
{
    std::vector<GpPointR> vVertex;
    std::vector<VertexId> vIndex;
    std::vector<std::vector<VertexId>> vContour;

    void Clear() noexcept
    {
        vVertex.clear();
        vIndex.clear();
        vContour.clear();
    }
};

// contourEnds holds exclusive offsets into points. All contours are implicitly closed.
// Triangle indices have positive XY orientation. Contours share the same vertex IDs,
// leave the fill on their left, and do not repeat the first ID at the end.
// The WPF scanner quantizes input onto a per-shape integer workspace. On failure out
// is unchanged; an empty fill succeeds and replaces out with an empty mesh.
HRESULT Tessellate(
    Mil_Out_buffer_ Mesh& Out,
    std::span<const GpPointR> spPoint,
    std::span<const VertexId> spEnd,
    bool bAlternateFill) noexcept;
ECK_MIL_TESS_NAMESPACE_END