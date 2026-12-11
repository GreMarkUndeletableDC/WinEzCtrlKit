#include "GeometryTessellator.h"
#include "WpfTessellator.h"

ECK_MIL_TESS_NAMESPACE_BEGIN
namespace
{
    struct PxcDelta
    {
        int y, x;
        double Value;
    };
    struct PxcPatch
    {
        int left, right;
        size_t top, bottom;
        BYTE tl, tr, bl, br;
        bool extended = false;
    };
    struct PxcKnot
    {
        int x;
        BYTE alpha;
        bool operator==(const PxcKnot&) const = default;
    };
    struct Join
    {
        VertexId In;
        VertexId Out;
    };
}

MIL_FORCEINLINE static Kw::Vector2 ToKwVector(GpPointR a) noexcept
{
    return { (float)a.X, (float)a.Y };
}
MIL_FORCEINLINE static GpPointR ToGpPointR(Kw::Vector2 a) noexcept
{
    return { a.x, a.y };
}

// 遍历输入路径
//  1. 转为GpPointR
//  2. 检索每个实心子图形的终点索引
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
    const auto EndFigure = [&]() noexcept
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
            EndFigure();
            bFill = (pInputType[i] & Kw::PathType::FgFill) != Kw::PathType::None;
        }
        else if (!bFill)
            continue;
        else if ((pInputType[i] & Kw::PathType::GmMask) != Kw::PathType::GmLine)
            return WGXERR_INPUT_NOT_LINE;

        if (bFill)
        {
            const auto pt = ToGpPointR(pInput[i]);
            if (vPoint.size() == idxBegin ||
                pt.X != vPoint.back().X ||
                pt.Y != vPoint.back().Y)
                vPoint.push_back(pt);
        }
    }
    EndFigure();
    return S_OK;
}

// for edge k -> k+1 emit A_k (inner, coverage 1), B_k (a_k + n_out) and C_k
// (a_{k+1} + n_out) with coverage 0; triangles (A_k,B_k,A_{k+1}) and
// (A_{k+1},B_k,C_k); at a convex corner add (C_{k-1},B_k,A_k). Reflex corners keep
// their two per-edge outer points without a wedge. No extra post-processing.
static HRESULT PostProcessAntiAlias(
    _In_ Kw::ITessellationHost* pHost,
    const Mesh& Mesh,
    bool bRawExtrusion) noexcept
{
    HRESULT hr;
    const auto cVertex = Mesh.vVertex.size();
    size_t cBoundaryPoint{}, cMaxJoin{};
    for (const auto& e : Mesh.vContour)
    {
        cBoundaryPoint += e.size();
        cMaxJoin = std::max(cMaxJoin, e.size());
    }

    hr = pHost->TslReserveVertex(UINT(cVertex + 2 * cBoundaryPoint));
    if (FAILED(hr))
        return hr;
    hr = pHost->TslReserveIndex(UINT(Mesh.vIndex.size() + 3 * cBoundaryPoint));
    if (FAILED(hr))
        return hr;

    const auto idxBase = pHost->TslGetVertexCount();
    const auto fRadius = pHost->TslGetAntiAliasBandWidth() * 0.5f;
    Kw::RawExtrusionVertex RawVertex{};

    const auto pWorkBuffer = (BYTE*)pHost->TslWorkBuffer(
        sizeof(GpPointR) * cVertex + sizeof(Join) * cMaxJoin);
    if (!pWorkBuffer)
        return E_OUTOFMEMORY;
    const auto pExtrusion = (GpPointR*)pWorkBuffer;
    ZeroMemory(pExtrusion, sizeof(GpPointR) * cVertex);
    for (const auto& e : Mesh.vContour)
    {
        const auto n = e.size();
        if (n < 3)
            continue;
        for (size_t i = 0; i < n; ++i)
        {
            const auto idx = e[i];
            const GpPointR pt = Mesh.vVertex[idx];
            const GpPointR a = Normalize(pt - Mesh.vVertex[e[(i + n - 1) % n]]);
            const GpPointR b = Normalize(Mesh.vVertex[e[(i + 1) % n]] - pt);
            const GpPointR na{ a.Y, -a.X }, nb{ b.Y, -b.X };
            pExtrusion[idx] = -Normalize(na + nb);
        }
    }

    for (size_t i = 0; i < cVertex; ++i)
    {
        if (bRawExtrusion)
        {
            RawVertex.pt = ToKwVector(Mesh.vVertex[i]);
            RawVertex.veExtrusion = ToKwVector(pExtrusion[i]);
            RawVertex.kCoverage = 1.f;
            pHost->TslAppendRawExtrusionVertex(RawVertex);
        }
        else
        {
            const GpPointR t = Mesh.vVertex[i] + pExtrusion[i] * fRadius;
            pHost->TslAppendVertex((float)t.X, (float)t.Y, 1.f);
        }
    }
    for (size_t i = 0; i < Mesh.vIndex.size(); i += 3)
        pHost->TslAppendTriangle(
            idxBase + Mesh.vIndex[i],
            idxBase + Mesh.vIndex[i + 1],
            idxBase + Mesh.vIndex[i + 2]);

    auto idxVertex = idxBase + (VertexId)cVertex;
    for (const auto& e : Mesh.vContour)
    {
        const auto n = e.size();
        if (n < 3)
            continue;
        const auto pJoin = (Join*)(pWorkBuffer + sizeof(GpPointR) * cVertex);
        for (size_t i = 0; i < n; ++i)
        {
            const auto idx = e[i];
            const GpPointR pt = Mesh.vVertex[idx];
            const GpPointR a = Normalize(pt - Mesh.vVertex[e[(i + n - 1) % n]]);
            const GpPointR b = Normalize(Mesh.vVertex[e[(i + 1) % n]] - pt);
            const GpPointR na{ a.Y, -a.X }, nb{ b.Y, -b.X };
            if (bRawExtrusion)
            {
                RawVertex.pt = ToKwVector(pt);
                RawVertex.kCoverage = 0.f;
                RawVertex.veExtrusion = ToKwVector(na);
                pHost->TslAppendRawExtrusionVertex(RawVertex);
                RawVertex.veExtrusion = ToKwVector(nb);
                pHost->TslAppendRawExtrusionVertex(RawVertex);
            }
            else
            {
                GpPointR t = pt + na * fRadius;
                pHost->TslAppendVertex((float)t.X, (float)t.Y, 0.f);
                t = pt + nb * fRadius;
                pHost->TslAppendVertex((float)t.X, (float)t.Y, 0.f);
            }
            idxVertex += 2;
            pJoin[i] = { idxVertex - 2, idxVertex - 1 };
            if (Cross(a, b) >= 0)// 如果必要，增加凸角Bevel；多边形为CCW，则左转为凸角
                pHost->TslAppendTriangle(idxVertex - 2, idxVertex - 1, idxBase + idx);
        }
        for (size_t i = 0; i < n; ++i)
        {
            const auto j = (i + 1) % n;
            const auto a = idxBase + e[i];
            const auto b = pJoin[i].Out;
            const auto c = pJoin[j].In;
            const auto d = idxBase + e[j];
            pHost->TslAppendTriangle(a, b, d);
            pHost->TslAppendTriangle(d, b, c);
        }
    }
    return S_OK;
}

// Sparse scanline integration of the already-resolved, oriented fill boundary. For each
// edge piece in one cell, add a trapezoid in that cell and its signed height to the right.
// A difference at the next cell makes processing independent of long constant spans.
static bool PxcAccumulateEdge(GpPointR a, GpPointR b, auto&& addDeltas) noexcept
{
    if (a.Y == b.Y)
        return true;
    const double sign = a.Y < b.Y ? -1 : 1; // A downward left-fill edge subtracts to its right.
    if (a.Y > b.Y)
        std::swap(a, b);
    const auto slope = (b.X - a.X) / (b.Y - a.Y);
    double ya = a.Y, xa = a.X;
    for (int y = (int)floor(a.Y); ya < b.Y; ++y)
    {
        const auto yb = std::min(b.Y, double(y + 1));
        const auto xb = yb == b.Y ? b.X : a.X + (yb - a.Y) * slope;
        double lo = std::min(xa, xb), hi = std::max(xa, xb);
        int x = (int)floor(lo);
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

// Place samples on pixel centers so there is no alpha step at row edges. Constant
// runs (including wholly transparent gaps between disconnected figures) cost O(1).
static bool PxcBuildPatch(
    const std::vector<std::vector<PxcKnot>>& rows,
    Mil_Out_buffer_ std::vector<PxcPatch>& patches) noexcept
{
    constexpr size_t kMaxPatches = 256 * 1024;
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
    return true;
}

static HRESULT PostProcessPixelCoverage(
    _In_ Kw::ITessellationHost* pHost,
    const Mesh& Mesh) noexcept
{
    constexpr size_t kMaxCoverageDeltas = 2 * 1024 * 1024;
    constexpr GpReal MaxCoord = 1 << 22; // x+0.5 must fit exactly in a float.
    HRESULT hr;

    GpReal xMin = MaxCoord, xMax = -MaxCoord, yMin = MaxCoord, yMax = -MaxCoord;
    for (const auto& e : Mesh.vVertex)
    {
        if (e.X > MaxCoord || e.X < -MaxCoord ||
            e.Y > MaxCoord || e.Y < -MaxCoord)
            return WGXERR_INPUT_LARGE_COORD;
        xMin = std::min(xMin, e.X);
        xMax = std::max(xMax, e.X);
        yMin = std::min(yMin, e.Y);
        yMax = std::max(yMax, e.Y);
    }
    const int top = (int)floor(yMin) - 1, bottom = (int)ceil(yMax);
    const int left = (int)floor(xMin) - 1, right = (int)ceil(xMax);
    const int width = right - left + 1, height = bottom - top + 1;
    if (height > 16384)
        return WGXERR_INPUT_LARGE_COORD;

    size_t pieces = 0;
    const auto accumulate = [&](const auto& add) noexcept
        {
            for (const auto& loop : Mesh.vContour)
                for (size_t i = 0; i < loop.size(); ++i)
                    if (!PxcAccumulateEdge(
                        Mesh.vVertex[loop[i]],
                        Mesh.vVertex[loop[(i + 1) % loop.size()]],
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
    std::vector<std::vector<PxcKnot>> rows(height);
    const auto sample = [](std::vector<PxcKnot>& row, int x, BYTE& prevAlpha, double coverage) noexcept
        {
            const auto alpha = BYTE(std::clamp(coverage, 0., 1.) * 255 + 0.5);
            if (alpha != prevAlpha)
            {
                if (row.empty() || row.back().x < x - 1)
                    row.push_back({ x - 1, prevAlpha });
                row.push_back({ x, alpha });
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
            return WGXERR_BUILD_FAILED;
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
        std::vector<PxcDelta> deltas;
        if (!accumulate([&](int y, int x, double a, double b)
            {
                deltas.push_back({ y,x,a });
                if (b != 0 && x + 1 < right)
                    deltas.push_back({ y,x + 1,b });
            }))
            return WGXERR_BUILD_FAILED;
        std::ranges::sort(deltas, [](const PxcDelta& a, const PxcDelta& b)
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

    std::vector<PxcPatch> patches;
    if (!PxcBuildPatch(rows, patches))
        return WGXERR_BUILD_FAILED;

    hr = pHost->TslReserveVertex((UINT)Mesh.vVertex.size());
    if (FAILED(hr))
        return hr;
    hr = pHost->TslReserveIndex(UINT(patches.size() * 6));
    if (FAILED(hr))
        return hr;

    const auto idxBase = pHost->TslGetVertexCount();
    auto idxVertex = idxBase;

    const auto vertex = [&](int x, size_t y, BYTE alpha) noexcept
        {
            pHost->TslAppendVertex(
                float(x) + 0.5f,
                float(top + (int)y) + 0.5f,
                alpha / 255.f);
            return idxVertex++;
        };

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
            pHost->TslAppendTriangle(tl, tr, bl);
        if (p.tr || p.bl || p.br)
            pHost->TslAppendTriangle(tr, br, bl);
    }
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
        eMode == Kw::TessellationMode::SkiaAntiAlias)
        return E_INVALIDARG;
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
    hr = Tessellate(pHost, Mesh, vPoint, vEnd,
        pHost->PaGetFillType() == Kw::FillType::Alternate);
    if (FAILED(hr))
        return hr;
    if (Mesh.vVertex.empty() || Mesh.vIndex.empty())
        return S_FALSE;

    // -- 后处理

    switch (eMode)
    {
    case Kw::TessellationMode::MilAliased:
    {
        hr = pHost->TslReserveVertex((UINT)Mesh.vVertex.size());
        if (FAILED(hr))
            return hr;
        hr = pHost->TslReserveIndex((UINT)Mesh.vIndex.size());
        if (FAILED(hr))
            return hr;
        const auto idxBase = pHost->TslGetVertexCount();
        for (const auto& e : Mesh.vVertex)
            pHost->TslAppendVertex((float)e.X, (float)e.Y, 1.f);
        for (size_t i = 0; i < Mesh.vIndex.size(); i += 3)
            pHost->TslAppendTriangle(
                idxBase + Mesh.vIndex[i],
                idxBase + Mesh.vIndex[i + 1],
                idxBase + Mesh.vIndex[i + 2]);
    }
    return S_OK;
    case Kw::TessellationMode::MilRawExtrusion:
        return PostProcessAntiAlias(pHost, Mesh, true);
    case Kw::TessellationMode::MilAntiAlias:
        return PostProcessAntiAlias(pHost, Mesh, false);
    case Kw::TessellationMode::MilPixelCoverage:
        return PostProcessPixelCoverage(pHost, Mesh);
    }
    return E_INVALIDARG;
}
ECK_MIL_TESS_NAMESPACE_END
