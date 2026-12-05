#include "GeometryTessellator.h"
#include "WpfTessellator.h"

namespace Kw = eck::Kw;
using TVertex = Kw::RawExtrusionVertex;

ECK_MIL_TESS_NAMESPACE_BEGIN
namespace
{
    struct Output
    {
        std::vector<TVertex> vertices;
        std::vector<TIndex> indices;
    };
    struct Delta
    {
        int y, x;
        double value;
    };
}

static constexpr double kRadius = 0.5;
static constexpr HRESULT kUnsupported = HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
static constexpr size_t kMaxCoverageDeltas = 2 * 1024 * 1024;

static Point operator+(Point a, Point b) noexcept { return { a.x + b.x, a.y + b.y }; }
static Point operator-(Point a, Point b) noexcept { return { a.x - b.x, a.y - b.y }; }
static Point operator*(Point a, double s) noexcept { return { a.x * s, a.y * s }; }
static double Dot(Point a, Point b) noexcept { return a.x * b.x + a.y * b.y; }
static double Cross(Point a, Point b) noexcept { return a.x * b.y - a.y * b.x; }
static Point Unit(Point a) noexcept
{
    const auto length = std::hypot(a.x, a.y);
    return length == 0 ? Point{} : a * (1 / length);
}
static Kw::Vector2 ToPointF(Point a) noexcept { return { (float)a.x, (float)a.y }; }
static Point ToPointD(Kw::Vector2 a) noexcept { return { a.x, a.y }; }
static Point Baked(const TVertex& v) noexcept
{
    // Round to the same precision as the actual host output before checking topology.
    return ToPointD(ToPointF(ToPointD(v.ptAnchor) + ToPointD(v.vExtrusion) * kRadius));
}

static HRESULT ReadPath(
    Kw::ITessellationHost& host,
    std::vector<Point>& points,
    std::vector<TIndex>& ends) noexcept
{
    const Kw::Vector2* src{};
    const Kw::PathType* types{};
    UINT count{};
    const auto hr = host.PaGetFlattenData(&src, &types, &count);
    if (FAILED(hr))
        return hr;
    if (count && (!src || !types))
        return E_INVALIDARG;
    points.reserve(count);
    bool filled = false;
    size_t begin = 0;
    const auto close = [&]() noexcept
        {
            if (points.size() > begin + 1 && points.back().x == points[begin].x &&
                points.back().y == points[begin].y)
                points.pop_back();
            if (points.size() - begin >= 3)
                ends.push_back((TIndex)points.size());
            else
                points.resize(begin);
            begin = points.size();
        };
    for (UINT i = 0; i < count; ++i)
    {
        if ((types[i] & Kw::PathType::FgBegin) != Kw::PathType{})
        {
            close();
            filled = (types[i] & Kw::PathType::FgFill) != Kw::PathType{};
        }
        else if (!filled)
            continue;
        else if ((types[i] & Kw::PathType::GmMask) != Kw::PathType::GmLine)
            return E_INVALIDARG; // A control point must not turn into a polygon vertex.
        if (!filled)
            continue;
        const auto pt = ToPointD(src[i]);
        if (!std::isfinite(pt.x) || !std::isfinite(pt.y))
            return E_INVALIDARG;
        if (points.size() == begin || pt.x != points.back().x || pt.y != points.back().y)
            points.push_back(pt);
    }
    close();
    return S_OK;
}

// for edge k -> k+1 emit A_k (inner, coverage 1), B_k (a_k + n_out) and C_k
// (a_{k+1} + n_out) with coverage 0; triangles (A_k,B_k,A_{k+1}) and
// (A_{k+1},B_k,C_k); at a convex corner add (C_{k-1},B_k,A_k). Reflex corners keep
// their two per-edge outer points without a wedge. No extra post-processing.
static bool BuildAA(const Mesh& mesh, Output& output) noexcept
{
    size_t boundaryPoints = 0;
    for (const auto& loop : mesh.contours)
        boundaryPoints += loop.size();
    if (uint64_t(mesh.vertices.size()) + 2ull * boundaryPoints > UINT_MAX ||
        uint64_t(mesh.indices.size()) + 8ull * boundaryPoints > UINT_MAX)
        return false;
    output.vertices.clear();
    output.indices.clear();
    output.vertices.reserve(mesh.vertices.size() + 2 * boundaryPoints);
    output.indices = mesh.indices;
    output.indices.reserve(mesh.indices.size() + 8 * boundaryPoints);
    for (const auto p : mesh.vertices)
        output.vertices.push_back({ ToPointF(p), {}, 1.f });
    struct Join { TIndex in, out; };
    std::vector<Join> joins;
    const auto makeOuter = [&](Point p, Point direction)
        {
            const auto i = (TIndex)output.vertices.size();
            output.vertices.push_back({ ToPointF(p), ToPointF(direction), 0.f });
            return i;
        };
    for (const auto& loop : mesh.contours)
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
            const auto p = mesh.vertices[id];
            const auto a = Unit(p - mesh.vertices[loop[(i + n - 1) % n]]);
            const auto b = Unit(mesh.vertices[loop[(i + 1) % n]] - p);
            const Point na{ a.y,-a.x }, nb{ b.y,-b.x };
            const auto bisector = na + nb;
            const auto length = Dot(bisector, bisector);
            output.vertices[id].vExtrusion = length < 1e-8 ? Kw::Vector2{}
            : ToPointF(Unit(bisector) * -1);
            const auto in = makeOuter(p, na), out = makeOuter(p, nb);
            joins.push_back({ in,out });
            if (Cross(a, b) >= 0)
                output.indices.insert(output.indices.end(), { in,out,id });
        }
        for (size_t i = 0; i < n; ++i)
        {
            const size_t j = (i + 1) % n;
            const auto a = loop[i], b = joins[i].out, c = joins[j].in, d = loop[j];
            output.indices.insert(output.indices.end(), { a,b,d,d,b,c });
        }
    }
    return true;
}

// Sparse scanline integration of the already-resolved, oriented fill boundary. For each
// edge piece in one cell, add a trapezoid in that cell and its signed height to the right.
// A difference at the next cell makes processing independent of long constant spans.
static bool AccumulateEdge(Point a, Point b, auto&& addDeltas) noexcept
{
    if (a.y == b.y)
        return true;
    const double sign = a.y < b.y ? -1 : 1; // A downward left-fill edge subtracts to its right.
    if (a.y > b.y)
        std::swap(a, b);
    const auto slope = (b.x - a.x) / (b.y - a.y);
    double ya = a.y, xa = a.x;
    for (int y = (int)std::floor(a.y); ya < b.y; ++y)
    {
        const auto yb = std::min(b.y, double(y + 1));
        const auto xb = yb == b.y ? b.x : a.x + (yb - a.y) * slope;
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
    for (const auto p : mesh.vertices)
    {
        if (!(std::abs(p.x) < kMaxCoord && std::abs(p.y) < kMaxCoord))
            return false;
        xmin = std::min(xmin, p.x);
        xmax = std::max(xmax, p.x);
        ymin = std::min(ymin, p.y);
        ymax = std::max(ymax, p.y);
    }
    const int top = (int)std::floor(ymin) - 1, bottom = (int)std::ceil(ymax);
    const int left = (int)std::floor(xmin) - 1, right = (int)std::ceil(xmax);
    const int width = right - left + 1, height = bottom - top + 1;
    if (height > 16384)
        return false;
    size_t pieces = 0;
    const auto accumulate = [&](const auto& add) noexcept
        {
            for (const auto& loop : mesh.contours)
                for (size_t i = 0; i < loop.size(); ++i)
                    if (!AccumulateEdge(mesh.vertices[loop[i]], mesh.vertices[loop[(i + 1) % loop.size()]],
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
                do { coverage += deltas[i++].value; } while (i < deltas.size() && y == deltas[i].y && x == deltas[i].x);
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
            const auto id = (TIndex)output.vertices.size();
            output.vertices.push_back({ {float(x) + 0.5f,float(top + (int)y) + 0.5f},{},alpha / 255.f });
            return id;
        };
    output.indices.reserve(patches.size() * 6);
    using Entry = std::pair<int, TIndex>;
    std::vector<Entry> oldBottom, newBottom;
    size_t y0 = size_t(-1), y1 = size_t(-1), cursor = 0;
    Entry lastTop{ INT_MIN, 0 };
    for (const auto& p : patches)
    {
        TIndex tl, tr, bl, br;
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
            output.indices.insert(output.indices.end(), { tl,tr,bl });
        if (p.tr || p.bl || p.br)
            output.indices.insert(output.indices.end(), { tr,br,bl });
    }
    return true;
}

static HRESULT Emit(Kw::ITessellationHost& host, const Output& output, bool realization) noexcept
{
    if (output.indices.empty())
        return S_OK;
    const auto base = host.TslGetVertexCount();
    if (output.vertices.size() > UINT_MAX - base || output.indices.size() > UINT_MAX)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
    auto hr = host.TslReserveVertex((UINT)output.vertices.size());
    if (FAILED(hr))
        return hr;
    hr = host.TslReserveIndex((UINT)output.indices.size());
    if (FAILED(hr))
        return hr;
    for (const auto& v : output.vertices)
    {
        if (realization)
            host.TslAppendRawExtrusionVertex(v);
        else
        {
            const auto pt = ToPointF(Baked(v));
            host.TslAppendVertex(pt.x, pt.y, v.fCoverage);
        }
    }
    for (size_t i = 0; i < output.indices.size(); i += 3)
        host.TslAppendTriangle(base + output.indices[i], base + output.indices[i + 1], base + output.indices[i + 2]);
    return S_OK;
}

HRESULT TessellateGeometry(Kw::ITessellationHost* pHost, Kw::TessellationMode mode) noexcept
{
    if (!pHost)
        return E_POINTER;
    if (pHost->PaIsEmpty())
        return S_OK;
    // Skia modes are dispatched by the public eck::Kw::TessellateGeometry entry.
    if (mode == Kw::TessellationMode::SkiaAliased || mode == Kw::TessellationMode::SkiaAntiAliased)
        return kUnsupported;

    std::vector<Point> points;
    std::vector<TIndex> ends;
    auto hr = ReadPath(*pHost, points, ends);
    if (FAILED(hr) || ends.empty())
        return hr;
    Mesh mesh;
    hr = Tessellate(
        points, ends,
        pHost->PaGetFillType() == Kw::FillType::Alternate,
        mesh);
    if (FAILED(hr) || mesh.indices.empty())
        return hr;
    Output output;
    switch (mode)
    {
    case Kw::TessellationMode::MilAliased:
        output.vertices.reserve(mesh.vertices.size());
        for (const auto p : mesh.vertices)
            output.vertices.push_back({ ToPointF(p), {}, 1.f });
        output.indices = std::move(mesh.indices);
        break;
    case Kw::TessellationMode::MilRawExtrusion:
        if (!BuildAA(mesh, output))
            return kUnsupported;
        return Emit(*pHost, output, true);
    case Kw::TessellationMode::MilAntiAliased:
        if (!BuildAA(mesh, output))
            return kUnsupported;
        break;
    case Kw::TessellationMode::MilPixelCoverage:
        if (!BuildPixelCoverage(mesh, output))
            return kUnsupported;
        break;
    default:
        return E_INVALIDARG;
    }
    return Emit(*pHost, output, false);
}
ECK_MIL_TESS_NAMESPACE_END
