#include "WpfTessellator.h"
#include "Tessellate.h"

#include <unordered_map>

ECK_MIL_TESS_NAMESPACE_BEGIN
class MeshSink final : public GeometrySink
{
private:
    Mesh* m_pMesh;
public:
    constexpr MeshSink(Mesh* pMesh_) noexcept : m_pMesh{ pMesh_ } {}

    HRESULT AddVertex(const GpPointR& pt, VertexId* id) noexcept override
    {
        *id = static_cast<VertexId>(m_pMesh->vVertex.size());
        m_pMesh->vVertex.push_back(pt);
        return S_OK;
    }

    GpPointR GetVertex(VertexId id) const noexcept override
    {
        return m_pMesh->vVertex[id];
    }

    HRESULT AddTriangle(VertexId a, VertexId b, VertexId c) noexcept override
    {
        if (a != b && a != c && b != c)
            m_pMesh->vIndex.insert(m_pMesh->vIndex.end(), { a, b, c });
        return S_OK;
    }
};

using EdgeKey = std::uint64_t;
MIL_FORCEINLINE constexpr EdgeKey UndirectedEdge(VertexId a, VertexId b) noexcept
{
    return (EdgeKey(std::min(a, b)) << 32) | std::max(a, b);
}

MIL_FORCEINLINE constexpr size_t NextCorner(size_t i) noexcept
{
    return (i % 3 == 2) ? (i - 2) : (i + 1);
}

// Pair directed half-edges of the CCW fill triangles. At a pinch vertex,
// walk through the incident filled fan instead of picking an arbitrary
// next edge by vertex ID. Each arc is visited once over all these walks.
static HRESULT ExtractContours(
    _In_ Kw::ITessellationHost* pHost,
    Mesh& Mesh) noexcept
{
    auto& vIndex = Mesh.vIndex;

    const auto pWorkBuffer = (BYTE*)pHost->TslWorkBuffer(
        (sizeof(size_t) + sizeof(bool)) * vIndex.size());
    if (!pWorkBuffer)
        return E_OUTOFMEMORY;

    const auto pOpposite = (size_t*)pWorkBuffer;
    const auto pVisited = (bool*)(pWorkBuffer + sizeof(size_t) * vIndex.size());
    for (size_t i = 0; i < vIndex.size(); ++i)
        pOpposite[i] = SIZE_MAX;
    ZeroMemory(pVisited, sizeof(bool) * vIndex.size());

    std::unordered_map<EdgeKey, size_t> hmEdge{};
    hmEdge.reserve(vIndex.size());

    for (size_t i = 0; i < vIndex.size(); ++i)
    {
        const auto a = vIndex[i], b = vIndex[NextCorner(i)];
        const auto [it, bInsert] = hmEdge.try_emplace(UndirectedEdge(a, b), i);
        if (!bInsert)
        {
            const auto j = it->second;
            if (pOpposite[j] != SIZE_MAX || vIndex[j] != b)
                return WGXERR_INTERNAL;
            pOpposite[j] = i;
            pOpposite[i] = j;
        }
    }

    for (size_t i = 0; i < vIndex.size(); ++i)
    {
        if (pOpposite[i] != SIZE_MAX || pVisited[i])
            continue;

        auto& e = Mesh.vContour.emplace_back();
        auto idxEdge = i;
        do
        {
            if (pVisited[idxEdge])
                return WGXERR_INTERNAL;
            pVisited[idxEdge] = true;
            e.push_back(vIndex[idxEdge]);

            idxEdge = NextCorner(idxEdge);
            while (pOpposite[idxEdge] != SIZE_MAX)
                idxEdge = NextCorner(pOpposite[idxEdge]);
        } while (idxEdge != i);

        if (e.size() < 3)
            return WGXERR_INTERNAL;
    }
    return S_OK;
}

static HRESULT FinishMesh(
    _In_ Kw::ITessellationHost* pHost,
    const CTessellator& Tessellator,
    Mesh& Mesh) noexcept
{
    auto& vIndex = Mesh.vIndex;

    // -- 过滤退化三角形

    bool bDegenerate = false;
    size_t idxWrite{};
    for (size_t i = 0; i < vIndex.size(); i += 3)
    {
        const auto a = vIndex[i], b = vIndex[i + 1], c = vIndex[i + 2];
        const auto t = Cross(Mesh.vVertex[a], Mesh.vVertex[b], Mesh.vVertex[c]);
        if (t > DBL_EPSILON)
        {
            if (!bDegenerate)
                continue;
            vIndex[idxWrite++] = a;
            vIndex[idxWrite++] = b;
            vIndex[idxWrite++] = c;
        }
        else if (!bDegenerate)
        {
            idxWrite = i;
            bDegenerate = true;
        }
    }
    if (bDegenerate)
        vIndex.resize(idxWrite);

    // -- 移除孤立顶点

    const auto pRemap = (VertexId*)pHost->TslWorkBuffer(
        sizeof(VertexId) * Mesh.vVertex.size());
    if (!pRemap)
        return E_OUTOFMEMORY;
    for (size_t i = 0; i < Mesh.vVertex.size(); ++i)
        pRemap[i] = InvalidVertexId;
    for (const auto idx : vIndex)
        pRemap[idx] = 0;

    VertexId idxVertex{};
    for (size_t i = 0; i < Mesh.vVertex.size(); ++i)
    {
        if (pRemap[i] == InvalidVertexId)
            continue;
        pRemap[i] = idxVertex;
        Mesh.vVertex[idxVertex++] = Tessellator.ToOutputPoint(Mesh.vVertex[i]);
    }
    Mesh.vVertex.resize(idxVertex);
    for (auto& idx : vIndex)
        idx = pRemap[idx];

    // --

    for (size_t i = 0; i < vIndex.size(); i += 3)
    {
        if (Cross(
            Tessellator.ToWorkspacePoint(Mesh.vVertex[vIndex[i]]),
            Tessellator.ToWorkspacePoint(Mesh.vVertex[vIndex[i + 1]]),
            Tessellator.ToWorkspacePoint(Mesh.vVertex[vIndex[i + 2]])) <= 0)
            return WGXERR_INTERNAL;
    }

    return ExtractContours(pHost, Mesh);
}

HRESULT Tessellate(
    _In_ Kw::ITessellationHost* pHost,
    Mil_Out_buffer_ Mesh& Out,
    std::span<const GpPointR> spPoint,
    std::span<const VertexId> spEndIndex,
    bool bAlternateFill) noexcept
{
    HRESULT hr;
    Out.Clear();
    if (spPoint.empty())
        return S_FALSE;

    WorkspaceBounds Bounds{ DBL_MAX, DBL_MAX, -DBL_MAX, -DBL_MAX };
    for (const auto& e : spPoint)
    {
        Bounds.left = std::min(Bounds.left, e.X);
        Bounds.top = std::min(Bounds.top, e.Y);
        Bounds.right = std::max(Bounds.right, e.X);
        Bounds.bottom = std::max(Bounds.bottom, e.Y);
    }

    MeshSink Sink{ &Out };
    CTessellator Tessellator{ Sink };
    bool bDegenerate{};
    hr = Tessellator.SetWorkspaceTransform(Bounds, bDegenerate);
    if (FAILED(hr))
        return hr;
    if (bDegenerate)
        return S_FALSE;

    Tessellator.SetFillMode(bAlternateFill ?
        MilFillMode::Alternate : MilFillMode::Winding);

    size_t idxBegin{};
    for (const auto idxEnd : spEndIndex)
    {
        hr = Tessellator.StartFigure(spPoint[idxBegin]);
        if (FAILED(hr))
            return hr;
        for (auto i = idxBegin + 1; i < idxEnd; ++i)
        {
            hr = Tessellator.AddLine(spPoint[i]);
            if (FAILED(hr))
                return hr;
        }
        hr = Tessellator.EndFigure();
        if (FAILED(hr))
            return hr;
        idxBegin = idxEnd;
    }

    hr = Tessellator.Scan();
    if (FAILED(hr))
        return hr;
    hr = FinishMesh(pHost, Tessellator, Out);
    if (FAILED(hr))
        return hr;
    return S_OK;
}
ECK_MIL_TESS_NAMESPACE_END