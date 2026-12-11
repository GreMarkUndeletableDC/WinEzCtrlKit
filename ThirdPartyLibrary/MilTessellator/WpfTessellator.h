#pragma once
#include "../../eck/ITessellationHost.h"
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

HRESULT Tessellate(
    _In_ Kw::ITessellationHost* pHost,
    Mil_Out_buffer_ Mesh& Out,
    std::span<const GpPointR> spPoint,
    std::span<const VertexId> spEnd,
    bool bAlternateFill) noexcept;
ECK_MIL_TESS_NAMESPACE_END