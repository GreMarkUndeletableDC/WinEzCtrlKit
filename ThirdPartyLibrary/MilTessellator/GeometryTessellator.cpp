#include "GeometryTessellator.h"
#include "WpfTessellator.h"

namespace Kw = eck::Kw;
using TVertex = Kw::RawExtrusionVertex;

ECK_MIL_TESS_NAMESPACE_BEGIN
namespace
{
    struct Output
    {
        std::vector<TVertex> vVertex;
        std::vector<VertexId> vIndex;
    };
    struct Delta
    {
        int y, x;
        double Value;
    };
}

static constexpr size_t kMaxCoverageDeltas = 2 * 1024 * 1024;

MIL_FORCEINLINE static Kw::Vector2 ToKwVector(GpPointR a) noexcept
{
    return { (float)a.X, (float)a.Y };
}
MIL_FORCEINLINE static GpPointR ToGpPointR(Kw::Vector2 a) noexcept
{
    return { a.x, a.y };
}

// 遍历输入路径
//   1. 转为GpPointR
//   2. 检索每个实心子图形的终点索引
static HRESULT ReadPath(
    _In_ Kw::ITessellationHost* pHost,
    Mil_Out_buffer_ std::vector<GpPointR>& vPoint,
    Mil_Out_buffer_ std::vector<VertexId>& vEnd) noexcept
{
    const Kw::Vector2* pInput{};
    const Kw::PathType* pInputType{};
    UINT cInput{};
    const auto hr = pHost->PaGetFlattenData(&pInput, &pInputType, &cInput);
    if (FAILED(hr))
        return hr;
    if (cInput && (!pInput || !pInputType))
        return WGXERR_INPUT_POINTER;

    vPoint.reserve(cInput);
    vEnd.clear();

    bool bFill{};
    size_t idxBegin{};
    const auto FigureEnd = [&]() noexcept
        {
            if (vPoint.size() > idxBegin + 1 &&
                vPoint.back().X == vPoint[idxBegin].X &&
                vPoint.back().Y == vPoint[idxBegin].Y)
                vPoint.pop_back();

            if (vPoint.size() - idxBegin >= 3)// 如果路径有效闭合，记录终点索引
                vEnd.push_back((VertexId)vPoint.size());
            else
                vPoint.resize(idxBegin);
            idxBegin = vPoint.size();
        };

    for (UINT i = 0; i < cInput; ++i)
    {
        if ((pInputType[i] & Kw::PathType::FgBegin) != Kw::PathType::None)
        {
            FigureEnd();
            bFill = (pInputType[i] & Kw::PathType::FgFill) != Kw::PathType::None;
        }
        else if (!bFill)
            continue;
        else if ((pInputType[i] & Kw::PathType::GmMask) != Kw::PathType::GmLine)
            return WGXERR_INPUT_NO_LINES;

        if (bFill)
        {
            const auto pt = ToGpPointR(pInput[i]);
            if (vPoint.size() == idxBegin ||
                pt.X != vPoint.back().X ||
                pt.Y != vPoint.back().Y)
                vPoint.push_back(pt);
        }
    }
    FigureEnd();
    return S_OK;
}

// for edge k -> k+1 emit A_k (inner, coverage 1), B_k (a_k + n_out) and C_k
// (a_{k+1} + n_out) with coverage 0; triangles (A_k,B_k,A_{k+1}) and
// (A_{k+1},B_k,C_k); at a convex corner add (C_{k-1},B_k,A_k). Reflex corners keep
// their two per-edge outer points without a wedge. No extra post-processing.
static bool BuildAA(const Mesh& mesh, Output& output) noexcept
{
    size_t boundaryPoints = 0;
    for (const auto& loop : mesh.vContour)
        boundaryPoints += loop.size();
    if (uint64_t(mesh.vVertex.size()) + 2ull * boundaryPoints > UINT_MAX ||
        uint64_t(mesh.vIndex.size()) + 8ull * boundaryPoints > UINT_MAX)
        return false;
    output.vVertex.clear();
    output.vIndex.clear();
    output.vVertex.reserve(mesh.vVertex.size() + 2 * boundaryPoints);
    output.vIndex = mesh.vIndex;
    output.vIndex.reserve(mesh.vIndex.size() + 8 * boundaryPoints);
    for (const auto p : mesh.vVertex)
        output.vVertex.push_back({ ToKwVector(p), {}, 1.f });
    struct Join { VertexId in, out; };
    std::vector<Join> joins;
    const auto makeOuter = [&](GpPointR p, GpPointR direction)
        {
            const auto i = (VertexId)output.vVertex.size();
            output.vVertex.push_back({ ToKwVector(p), ToKwVector(direction), 0.f });
            return i;
        };
    for (const auto& loop : mesh.vContour)
    {
        const auto n = loop.size();
        if (n < 3)
            continue; // D2D's degenerate branch keeps the fill and skips only the ring.
        joins.clear();
        for (size_t i = 0; i < n; ++i)
        {
            const auto id = loop[i];
            // D2D keeps one output vertex per scanner vertex even when two contour
            // sectors meet there; the last extrusion wins and both rings share it.
            const auto p = mesh.vVertex[id];
            const auto a = Unit(p - mesh.vVertex[loop[(i + n - 1) % n]]);
            const auto b = Unit(mesh.vVertex[loop[(i + 1) % n]] - p);
            const GpPointR na{ a.Y, -a.X }, nb{ b.Y, -b.X };
            const auto bisector = na + nb;
            const auto length = Dot(bisector, bisector);
            output.vVertex[id].vExtrusion =
                length < 1e-8 ? Kw::Vector2{} : ToKwVector(Unit(bisector) * -1);
            const auto in = makeOuter(p, na), out = makeOuter(p, nb);
            joins.push_back({ in,out });
            if (Cross(a, b) >= 0)
                output.vIndex.insert(output.vIndex.end(), { in,out,id });
        }
        for (size_t i = 0; i < n; ++i)
        {
            const size_t j = (i + 1) % n;
            const auto a = loop[i], b = joins[i].out, c = joins[j].in, d = loop[j];
            output.vIndex.insert(output.vIndex.end(), { a,b,d,d,b,c });
        }
    }
    return true;
}

// Sparse scanline integration of the already-resolved, oriented fill boundary. For each
// edge piece in one cell, add a trapezoid in that cell and its signed height to the right.
// A difference at the next cell makes processing independent of long constant spans.
static bool AccumulateEdge(GpPointR a, GpPointR b, auto&& addDeltas) noexcept
{
    if (a.Y == b.Y)
        return true;
    const double sign = a.Y < b.Y ? -1 : 1; // A downward left-fill edge subtracts to its right.
    if (a.Y > b.Y)
        std::swap(a, b);
    const auto slope = (b.X - a.X) / (b.Y - a.Y);
    double ya = a.Y, xa = a.X;
    for (int y = (int)std::floor(a.Y); ya < b.Y; ++y)
    {
        const auto yb = std::min(b.Y, double(y + 1));
        const auto xb = yb == b.Y ? b.X : a.X + (yb - a.Y) * slope;
        double lo = std::min(xa, xb), hi = std::max(xa, xb);
        int x = (int)std::floor(lo);
        const auto add = [&](double end, double height)
            {
                const auto part = height * (x + 1 - (lo + end) * 0.5);
                return addDeltas(y, x, part, height - part);
            };
        const auto height = (yb - ya) * sign;
        if (hi <= x + 1)
        {
            if (!add(hi, height))
                return false;
        }
        else
        {
            const auto hPerX = height / (hi - lo);
            while (hi > x + 1)
            {
                if (!add(x + 1, (x + 1 - lo) * hPerX))
                    return false;
                lo = ++x;
            }
            if (!add(hi, (hi - lo) * hPerX))
                return false;
        }
        ya = yb;
        xa = xb;
    }
    return true;
}

static bool BuildPixelCoverage(const Mesh& mesh, Output& output) noexcept
{
    constexpr double kMaxCoord = 1 << 22; // x+0.5 must fit exactly in a float.
    double xmin = kMaxCoord, xmax = -kMaxCoord, ymin = kMaxCoord, ymax = -kMaxCoord;
    for (const auto p : mesh.vVertex)
    {
        if (!(std::abs(p.X) < kMaxCoord && std::abs(p.Y) < kMaxCoord))
            return false;
        xmin = std::min(xmin, p.X);
        xmax = std::max(xmax, p.X);
        ymin = std::min(ymin, p.Y);
        ymax = std::max(ymax, p.Y);
    }
    const int top = (int)std::floor(ymin) - 1, bottom = (int)std::ceil(ymax);
    const int left = (int)std::floor(xmin) - 1, right = (int)std::ceil(xmax);
    const int width = right - left + 1, height = bottom - top + 1;
    if (height > 16384)
        return false;
    size_t pieces = 0;
    const auto accumulate = [&](const auto& add) noexcept
        {
            for (const auto& loop : mesh.vContour)
                for (size_t i = 0; i < loop.size(); ++i)
                    if (!AccumulateEdge(mesh.vVertex[loop[i]], mesh.vVertex[loop[(i + 1) % loop.size()]],
                        [&](int y, int x, double a, double b)
                        {
                            if (++pieces > kMaxCoverageDeltas / 2)
                                return false;
                            if (x < right)
                                add(y, x, a, b);
                            return true;
                        }))
                        return false;
            return true;
        };
    struct Knot { int x; BYTE alpha; bool operator==(const Knot&) const = default; };
    std::vector<std::vector<Knot>> rows(height);
    const auto sample = [](std::vector<Knot>& row, int x, BYTE& prevAlpha, double coverage) noexcept
        {
            const auto alpha = (BYTE)(std::clamp(coverage, 0., 1.) * 255 + 0.5);
            if (alpha != prevAlpha)
            {
                if (row.empty() || row.back().x < x - 1)
                    row.push_back({ x - 1,prevAlpha });
                row.push_back({ x,alpha });
                prevAlpha = alpha;
            }
        };
    const auto count = uint64_t(width) * height;
    if (count <= 256 * 1024)
    {
        std::vector<double> deltas((size_t)count);
        if (!accumulate([&](int y, int x, double a, double b)
            {
                const size_t i = size_t(y - top) * width + size_t(x - left);
                deltas[i] += a;
                deltas[i + 1] += b;
            }))
            return false;
        for (int y = 0; y < height; ++y)
        {
            double coverage = 0;
            BYTE prevAlpha = 0;
            for (int x = 1; x + 1 < width; ++x)
            {
                coverage += deltas[size_t(y) * width + x];
                sample(rows[y], left + x, prevAlpha, coverage);
            }
            sample(rows[y], right, prevAlpha, 0);
        }
    }
    else
    {
        std::vector<Delta> deltas;
        if (!accumulate([&](int y, int x, double a, double b)
            {
                deltas.push_back({ y,x,a });
                if (b != 0 && x + 1 < right)
                    deltas.push_back({ y,x + 1,b });
            }))
            return false;
        std::ranges::sort(deltas, [](const Delta& a, const Delta& b)
            { return a.y == b.y ? a.x < b.x : a.y < b.y; });
        for (size_t i = 0; i < deltas.size();)
        {
            const int y = deltas[i].y;
            auto& row = rows[size_t(y - top)];
            double coverage = 0;
            BYTE prevAlpha = 0;
            while (i < deltas.size() && y == deltas[i].y)
            {
                const int x = deltas[i].x;
                do { coverage += deltas[i++].Value; } while (i < deltas.size() && y == deltas[i].y && x == deltas[i].x);
                sample(row, x, prevAlpha, coverage);
            }
            sample(row, right, prevAlpha, 0);
        }
    }
    // Place samples on pixel centers so there is no alpha step at row edges. Constant
    // runs (including wholly transparent gaps between disconnected figures) cost O(1).
    constexpr size_t kMaxPatches = 256 * 1024;
    struct Patch
    {
        int left, right;
        size_t top, bottom;
        BYTE tl, tr, bl, br;
        bool extended = false;
    };
    std::vector<Patch> patches;
    std::vector<size_t> previousFlat, flat;
    for (size_t y = 0; y + 1 < rows.size();)
    {
        const auto& upper = rows[y];
        size_t next = y + 1;
        if (upper == rows[next])
            while (next + 1 < rows.size() && upper == rows[next + 1])
                ++next;
        const auto& lower = rows[next];
        size_t i = 0, j = 0, prev = 0;
        int x = INT_MIN;
        BYTE a = 0, b = 0;
        while (i < upper.size() || j < lower.size())
        {
            const int end = std::min(i < upper.size() ? upper[i].x : INT_MAX,
                j < lower.size() ? lower[j].x : INT_MAX);
            const auto c = i < upper.size() && upper[i].x == end ? upper[i++].alpha : a;
            const auto d = j < lower.size() && lower[j].x == end ? lower[j++].alpha : b;
            if (x != INT_MIN && (a || b || c || d))
            {
                auto index = patches.size();
                if (a == b && c == d)
                {
                    while (prev < previousFlat.size() && patches[previousFlat[prev]].left < x)
                        ++prev;
                    if (prev != previousFlat.size())
                    {
                        const auto& p = patches[previousFlat[prev]];
                        if (p.left == x && p.right == end && p.tl == a && p.tr == c)
                            index = previousFlat[prev];
                    }
                    flat.push_back(index);
                }
                if (index == patches.size())
                {
                    if (index == kMaxPatches)
                        return false;
                    patches.push_back({ x,end,y,next,a,c,b,d });
                }
                else
                {
                    patches[index].bottom = next;
                    patches[index].extended = true;
                }
            }
            x = end;
            a = c;
            b = d;
        }
        previousFlat.swap(flat);
        flat.clear();
        y = next;
    }

    const auto vertex = [&](int x, size_t y, BYTE alpha) noexcept
        {
            const auto id = (VertexId)output.vVertex.size();
            output.vVertex.push_back({ {float(x) + 0.5f,float(top + (int)y) + 0.5f},{},alpha / 255.f });
            return id;
        };
    output.vIndex.reserve(patches.size() * 6);
    using Entry = std::pair<int, VertexId>;
    std::vector<Entry> oldBottom, newBottom;
    size_t y0 = size_t(-1), y1 = size_t(-1), cursor = 0;
    Entry lastTop{ INT_MIN, 0 };
    for (const auto& p : patches)
    {
        VertexId tl, tr, bl, br;
        if (p.extended)
        {
            tl = vertex(p.left, p.top, p.tl);
            tr = vertex(p.right, p.top, p.tr);
            bl = vertex(p.left, p.bottom, p.bl);
            br = vertex(p.right, p.bottom, p.br);
        }
        else
        {
            if (p.top != y0)
            {
                oldBottom.swap(newBottom);
                newBottom.clear();
                if (p.top != y1)
                    oldBottom.clear();
                y0 = p.top;
                y1 = p.bottom;
                cursor = 0;
                lastTop.first = INT_MIN;
            }
            const auto upper = [&](int x, BYTE alpha)
                {
                    if (lastTop.first != x)
                    {
                        while (cursor < oldBottom.size() && oldBottom[cursor].first < x)
                            ++cursor;
                        lastTop = { x, cursor < oldBottom.size() && oldBottom[cursor].first == x ?
                            oldBottom[cursor].second : vertex(x,y0,alpha) };
                    }
                    return lastTop.second;
                };
            const auto lower = [&](int x, BYTE alpha)
                {
                    if (newBottom.empty() || newBottom.back().first != x)
                        newBottom.emplace_back(x, vertex(x, y1, alpha));
                    return newBottom.back().second;
                };
            tl = upper(p.left, p.tl);
            tr = upper(p.right, p.tr);
            bl = lower(p.left, p.bl);
            br = lower(p.right, p.br);
        }
        if (p.tl || p.tr || p.bl)
            output.vIndex.insert(output.vIndex.end(), { tl,tr,bl });
        if (p.tr || p.bl || p.br)
            output.vIndex.insert(output.vIndex.end(), { tr,br,bl });
    }
    return true;
}

static HRESULT Emit(Kw::ITessellationHost& host, const Output& output, bool rawExtrusion) noexcept
{
    if (output.vIndex.empty())
        return S_OK;
    const auto base = host.TslGetVertexCount();
    if (output.vVertex.size() > UINT_MAX - base || output.vIndex.size() > UINT_MAX)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
    auto hr = host.TslReserveVertex((UINT)output.vVertex.size());
    if (FAILED(hr))
        return hr;
    hr = host.TslReserveIndex((UINT)output.vIndex.size());
    if (FAILED(hr))
        return hr;
    const auto radius = host.TslGetAaBandWidth() * 0.5f;
    for (const auto& v : output.vVertex)
    {
        if (rawExtrusion)
            host.TslAppendRawExtrusionVertex(v);
        else
        {
            const auto pt = v.ptAnchor + v.vExtrusion * radius;
            host.TslAppendVertex(pt.x, pt.y, v.kCoverage);
        }
    }
    for (size_t i = 0; i < output.vIndex.size(); i += 3)
        host.TslAppendTriangle(base + output.vIndex[i], base + output.vIndex[i + 1], base + output.vIndex[i + 2]);
    return S_OK;
}

HRESULT TessellateGeometry(
    _In_ Kw::ITessellationHost* pHost,
    Kw::TessellationMode eMode) noexcept
{
    HRESULT hr;
    if (!pHost)
        return E_POINTER;
    if (eMode == Kw::TessellationMode::SkiaAliased ||
        eMode == Kw::TessellationMode::SkiaAntiAliased)
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    if (pHost->PaIsEmpty())
        return S_FALSE;

    // -- 读入路径数据

    std::vector<GpPointR> vPoint{};
    std::vector<VertexId> vEnd{};
    hr = ReadPath(pHost, vPoint, vEnd);
    if (FAILED(hr))
        return hr;
    if (vPoint.empty())
        return S_FALSE;

    // -- WpfGfx无抗锯齿细分

    Mesh Mesh{};
    hr = Tessellate(Mesh, vPoint, vEnd,
        pHost->PaGetFillType() == Kw::FillType::Alternate);
    if (FAILED(hr))
        return hr;
    if (Mesh.vVertex.empty())
        return S_FALSE;

    // -- 后处理，增加抗锯齿并录制到ITessellationHost

    Output output;
    switch (eMode)
    {
    case Kw::TessellationMode::MilAliased:
        output.vVertex.reserve(Mesh.vVertex.size());
        for (const auto p : Mesh.vVertex)
            output.vVertex.push_back({ ToKwVector(p), {}, 1.f });
        output.vIndex = std::move(Mesh.vIndex);
        break;
    case Kw::TessellationMode::MilRawExtrusion:
        if (!BuildAA(Mesh, output))
            return WGXERR_BUILD_FAILED;
        return Emit(*pHost, output, true);
    case Kw::TessellationMode::MilAntiAliased:
        if (!BuildAA(Mesh, output))
            return WGXERR_BUILD_FAILED;
        break;
    case Kw::TessellationMode::MilPixelCoverage:
        if (!BuildPixelCoverage(Mesh, output))
            return WGXERR_BUILD_FAILED;
        break;
    default:
        return E_INVALIDARG;
    }
    return Emit(*pHost, output, false);
}
ECK_MIL_TESS_NAMESPACE_END
