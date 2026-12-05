#include "Tessellate.h"

#include <unordered_map>

ECK_MIL_TESS_NAMESPACE_BEGIN
static double Cross(const Point& a, const Point& b, const Point& c) noexcept
{
    return (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
}

class MeshSink final : public GeometrySink
{
public:
    Mesh mesh;

    HRESULT AddVertex(const GpPointR& point, VertexId* id) override
    {
        if (mesh.vertices.size() == InvalidVertex)
            return E_OUTOFMEMORY;
        *id = static_cast<VertexId>(mesh.vertices.size());
        mesh.vertices.push_back({ point.X, point.Y });
        return S_OK;
    }

    GpPointR GetVertex(VertexId id) const override
    {
        return { mesh.vertices[id].x, mesh.vertices[id].y };
    }

    HRESULT AddTriangle(VertexId a, VertexId b, VertexId c) override
    {
        if (a != b && a != c && b != c)
            mesh.indices.insert(mesh.indices.end(), { a, b, c });
        return S_OK;
    }
};

using EdgeKey = std::uint64_t;
EdgeKey UndirectedEdge(VertexId a, VertexId b)
{
    return (EdgeKey((std::min)(a, b)) << 32) | (std::max)(a, b);
}

std::size_t NextCorner(std::size_t i)
{
    return i % 3 == 2 ? i - 2 : i + 1;
}

// Pair directed half-edges of the CCW fill triangles. At a pinch vertex,
// walk through the incident filled fan instead of picking an arbitrary
// next edge by vertex ID. Each arc is visited once over all these walks.
HRESULT ExtractContours(Mesh& mesh)
{
    auto& idx = mesh.indices;
    constexpr auto none = (std::numeric_limits<std::size_t>::max)();
    std::vector<std::size_t> opposite(idx.size(), none);
    std::unordered_map<EdgeKey, std::size_t> edges;
    edges.reserve(idx.size());
    for (std::size_t i = 0; i < idx.size(); ++i)
    {
        const auto a = idx[i], b = idx[NextCorner(i)];
        const auto [it, inserted] = edges.try_emplace(UndirectedEdge(a, b), i);
        if (!inserted)
        {
            const auto j = it->second;
            if (opposite[j] != none || idx[j] != b)
                return E_FAIL;
            opposite[j] = i;
            opposite[i] = j;
        }
    }

    std::vector<bool> visited(idx.size());
    for (std::size_t i = 0; i < idx.size(); ++i)
    {
        if (opposite[i] != none || visited[i])
            continue;

        auto& loop = mesh.contours.emplace_back();
        auto edge = i;
        do
        {
            if (visited[edge])
                return E_FAIL;
            visited[edge] = true;
            loop.push_back(idx[edge]);

            edge = NextCorner(edge);
            while (opposite[edge] != none)
                edge = NextCorner(opposite[edge]);
        } while (edge != i);

        if (loop.size() < 3)
            return E_FAIL;
    }
    return S_OK;
}

HRESULT FinishMesh(const CTessellator& tessellator, Mesh& mesh)
{
    auto& idx = mesh.indices;
    std::size_t written = 0;
    for (std::size_t i = 0; i < idx.size(); i += 3)
    {
        const auto a = idx[i], b = idx[i + 1], c = idx[i + 2];
        const auto cross = Cross(mesh.vertices[a], mesh.vertices[b], mesh.vertices[c]);
        if (cross < 0)
            return E_FAIL;
        if (cross > 0)
        {
            idx[written++] = a;
            idx[written++] = b;
            idx[written++] = c;
        }
    }
    idx.resize(written);

    // Keep only vertices referenced by at least one nondegenerate triangle.
    std::vector<VertexId> remap(mesh.vertices.size(), InvalidVertex);
    for (auto id : idx)
        remap[id] = 0;
    VertexId vertexCount = 0;
    for (std::size_t i = 0; i < remap.size(); ++i)
    {
        if (remap[i] == InvalidVertex)
            continue;
        const auto p = tessellator.ToOutputPoint({ mesh.vertices[i].x, mesh.vertices[i].y });
        if (!std::isfinite(p.X) || !std::isfinite(p.Y))
            return E_FAIL;
        remap[i] = vertexCount;
        mesh.vertices[vertexCount++] = { p.X, p.Y };
    }
    mesh.vertices.resize(vertexCount);
    for (auto& id : idx)
        id = remap[id];
    // Check after storing the output coordinates. Measuring the rounded
    // output in workspace units avoids overflow or underflow of the area.
    auto workspace = [&](VertexId id) {
        const auto& p = mesh.vertices[id];
        const auto q = tessellator.ToWorkspacePoint({ p.x, p.y });
        return Point{ q.X, q.Y };
        };
    for (std::size_t i = 0; i < idx.size(); i += 3)
        if (!(Cross(workspace(idx[i]), workspace(idx[i + 1]), workspace(idx[i + 2])) > 0))
            return E_FAIL;
    return ExtractContours(mesh);
}

HRESULT Tessellate(
    std::span<const Point> points,
    std::span<const std::uint32_t> contourEnds,
    bool evenOdd,
    Mesh& out) noexcept
{
    if ((contourEnds.empty() ? 0 : contourEnds.back()) != points.size())
        return E_INVALIDARG;
    std::size_t begin = 0;
    for (auto end : contourEnds)
    {
        if (end < begin || end > points.size())
            return E_INVALIDARG;
        begin = end;
    }

    auto inf = std::numeric_limits<double>::infinity();
    WorkspaceBounds bounds{ inf, inf, -inf, -inf };
    for (const auto& p : points)
    {
        bounds.left = std::min(bounds.left, p.x);
        bounds.top = std::min(bounds.top, p.y);
        bounds.right = std::max(bounds.right, p.x);
        bounds.bottom = std::max(bounds.bottom, p.y);
    }
    if (points.empty())
    {
        out = {};
        return S_OK;
    }

    MeshSink sink;
    CTessellator tessellator(sink);
    bool degenerate = false;
    HRESULT hr = tessellator.SetWorkspaceTransform(bounds, degenerate);
    if (FAILED(hr))
        return hr;
    if (degenerate)
    {
        out = {};
        return S_OK;
    }

    tessellator.SetFillMode(evenOdd ? MilFillMode::Alternate : MilFillMode::Winding);
    begin = 0;
    for (auto end : contourEnds)
    {
        if (end - begin >= 3)
        {
            hr = tessellator.StartFigure({ points[begin].x, points[begin].y });
            if (FAILED(hr))
                return hr;
            for (auto i = begin + 1; i < end; ++i)
            {
                hr = tessellator.AddLine({ points[i].x, points[i].y });
                if (FAILED(hr))
                    return hr;
            }
            hr = tessellator.EndFigure();
            if (FAILED(hr))
                return hr;
        }
        begin = end;
    }

    hr = tessellator.Scan();
    if (SUCCEEDED(hr))
        hr = FinishMesh(tessellator, sink.mesh);
    if (SUCCEEDED(hr))
        out = std::move(sink.mesh);
    return hr;
}
ECK_MIL_TESS_NAMESPACE_END