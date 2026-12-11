#include "GeometryTessellator.h"
#include "WpfTessellator.h"

#include <algorithm>

ECK_MIL_TESS_NAMESPACE_BEGIN
namespace
{
    struct PXC_DELTA
    {
        int y, x;
        double Value;
    };
    struct PXC_PATCH
    {
        int left, right;
        size_t top, bottom;
        BYTE tl, tr, bl, br;
        bool extended = false;
    };
    struct PXC_KNOT
    {
        int x;
        BYTE alpha;
        bool operator==(const PXC_KNOT&) const = default;
    };
    struct PXC_ROW
    {
        size_t first;
        size_t count;
    };
    struct PXC_ENTRY
    {
        int x;
        VertexId id;
    };
    struct JOIN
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
        sizeof(GpPointR) * cVertex + sizeof(JOIN) * cMaxJoin);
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
        const auto pJoin = (JOIN*)(pWorkBuffer + sizeof(GpPointR) * cVertex);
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

static bool PxcAccumulateEdge(GpPointR a, GpPointR b, auto&& AddDeltas) noexcept
{
    if (a.Y == b.Y)
        return true;
    const double sign = a.Y < b.Y ? -1 : 1; // 向下的左边填充边对其右侧为负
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
        const auto Add = [&](double end, double height)
            {
                const auto part = height * (x + 1 - (lo + end) * 0.5);
                return AddDeltas(y, x, part, height - part);
            };
        const auto height = (yb - ya) * sign;
        if (hi <= x + 1)
        {
            if (!Add(hi, height))
                return false;
        }
        else
        {
            const auto hPerX = height / (hi - lo);
            while (hi > x + 1)
            {
                if (!Add(x + 1, (x + 1 - lo) * hPerX))
                    return false;
                lo = ++x;
            }
            if (!Add(hi, (hi - lo) * hPerX))
                return false;
        }
        ya = yb;
        xa = xb;
    }
    return true;
}

static bool PxcRowEqual(
    const PXC_KNOT* pKnots,
    const PXC_ROW& a,
    const PXC_ROW& b) noexcept
{
    return a.count == b.count &&
        std::equal(pKnots + a.first, pKnots + a.first + a.count, pKnots + b.first);
}

static bool PxcBuildPatch(
    const PXC_ROW* pRows,
    const PXC_KNOT* pKnots,
    size_t cRow,
    PXC_PATCH* pPatches,
    size_t cPatchCap,
    size_t* pFlatPrev,
    size_t* pFlatCur,
    size_t& cPatch) noexcept
{
    size_t cFlatPrev = 0, cFlatCur = 0;
    for (size_t y = 0; y + 1 < cRow;)
    {
        size_t yNext = y + 1;
        if (PxcRowEqual(pKnots, pRows[y], pRows[yNext]))
            while (yNext + 1 < cRow && PxcRowEqual(pKnots, pRows[y], pRows[yNext + 1]))
                ++yNext;

        const auto* pUpper = pKnots + pRows[y].first;
        const auto* pLower = pKnots + pRows[yNext].first;
        const auto cUpper = pRows[y].count, cLower = pRows[yNext].count;

        size_t i = 0, j = 0, iPrev = 0;
        int x = INT_MIN;
        BYTE a = 0, b = 0;
        while (i < cUpper || j < cLower)
        {
            const int nEnd = std::min(i < cUpper ? pUpper[i].x : INT_MAX,
                j < cLower ? pLower[j].x : INT_MAX);
            const auto c = i < cUpper && pUpper[i].x == nEnd ? pUpper[i++].alpha : a;
            const auto d = j < cLower && pLower[j].x == nEnd ? pLower[j++].alpha : b;
            if (x != INT_MIN && (a || b || c || d))
            {
                auto idxPatch = cPatch;
                if (a == b && c == d)
                {
                    while (iPrev < cFlatPrev && pPatches[pFlatPrev[iPrev]].left < x)
                        ++iPrev;
                    if (iPrev < cFlatPrev)
                    {
                        const auto& Patch = pPatches[pFlatPrev[iPrev]];
                        if (Patch.left == x && Patch.right == nEnd &&
                            Patch.tl == a && Patch.tr == c)
                            idxPatch = pFlatPrev[iPrev];
                    }
                    pFlatCur[cFlatCur++] = idxPatch;
                }
                if (idxPatch == cPatch)
                {
                    if (cPatch == cPatchCap)
                        return false;
                    pPatches[cPatch++] = { x, nEnd, y, yNext, a, c, b, d };
                }
                else
                {
                    pPatches[idxPatch].bottom = yNext;
                    pPatches[idxPatch].extended = true;
                }
            }
            x = nEnd;
            a = c;
            b = d;
        }
        std::swap(pFlatPrev, pFlatCur);
        cFlatPrev = cFlatCur;
        cFlatCur = 0;
        y = yNext;
    }
    return true;
}

static HRESULT PostProcessPixelCoverage(
    _In_ Kw::ITessellationHost* pHost,
    const Mesh& Mesh) noexcept
{
    constexpr size_t MaxPieceCount = 1024 * 1024;
    constexpr size_t MaxPatchCount = 256 * 1024;
    constexpr size_t MaxDenseCell = 256 * 1024;
    constexpr int MaxPixelHeight = 16384;
    constexpr GpReal MaxCoord = 1 << 22; // x+0.5必须能被float精确表示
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
    if (height > MaxPixelHeight)
        return WGXERR_INPUT_LARGE_COORD;

    size_t cPieceBound = 0;
    for (const auto& vContour : Mesh.vContour)
    {
        const auto cPoint = vContour.size();
        for (size_t i = 0; i < cPoint; ++i)
        {
            const auto& a = Mesh.vVertex[vContour[i]];
            const auto& b = Mesh.vVertex[vContour[(i + 1) % cPoint]];
            const auto dDy = std::abs(b.Y - a.Y);
            if (dDy == 0)
                continue;
            // 行数不超过ceil(|dy|) + 1，每行的格数不超过floor(|dx|) + 3
            const auto cPieceCell = (size_t(std::ceil(dDy)) + 1) *
                (size_t(std::floor(std::abs(b.X - a.X))) + 3);
            cPieceBound = cPieceCell > MaxPieceCount - cPieceBound ?
                MaxPieceCount : cPieceBound + cPieceCell;
        }
    }

    const auto cCell = uint64_t(width) * height;
    const bool bDense = cCell <= MaxDenseCell;
    const size_t cRow = size_t(height);
    const size_t cDelta = bDense ? size_t(cCell) : 2 * cPieceBound;
    const size_t cKnotCap = 2 * cDelta + 2 * cRow;
    const size_t cPatchCap = std::min(MaxPatchCount, 2 * cKnotCap);
    const size_t cEntryCap = std::min(size_t(width) + 2, 2 * cPatchCap + 2);
    const size_t cbDelta = bDense ? size_t(cCell) * sizeof(double) : cDelta * sizeof(PXC_DELTA);
    const size_t cbArena =
        sizeof(PXC_ROW) * cRow + cbDelta + sizeof(PXC_KNOT) * cKnotCap +
        sizeof(PXC_PATCH) * cPatchCap + sizeof(size_t) * cPatchCap * 2 +
        sizeof(PXC_ENTRY) * cEntryCap * 2;

    auto pCursor = (BYTE*)pHost->TslWorkBuffer(cbArena);
    if (!pCursor)
        return E_OUTOFMEMORY;

    const auto pRows = (PXC_ROW*)pCursor;
    pCursor += sizeof(PXC_ROW) * cRow;
    const auto pDelta = pCursor;
    pCursor += cbDelta;
    const auto pKnots = (PXC_KNOT*)pCursor;
    pCursor += sizeof(PXC_KNOT) * cKnotCap;
    const auto pPatches = (PXC_PATCH*)pCursor;
    pCursor += sizeof(PXC_PATCH) * cPatchCap;
    auto pFlatPrev = (size_t*)pCursor;
    pCursor += sizeof(size_t) * cPatchCap;
    auto pFlatCur = (size_t*)pCursor;
    pCursor += sizeof(size_t) * cPatchCap;
    auto pOldBottom = (PXC_ENTRY*)pCursor;
    pCursor += sizeof(PXC_ENTRY) * cEntryCap;
    auto pNewBottom = (PXC_ENTRY*)pCursor;

    ZeroMemory(pRows, sizeof(PXC_ROW) * cRow);

    size_t cPiece = 0;
    const auto Accumulate = [&](const auto& Add) noexcept
        {
            for (const auto& e : Mesh.vContour)
                for (size_t i = 0; i < e.size(); ++i)
                    if (!PxcAccumulateEdge(
                        Mesh.vVertex[e[i]],
                        Mesh.vVertex[e[(i + 1) % e.size()]],
                        [&](int y, int x, double a, double b)
                        {
                            if (++cPiece > MaxPieceCount)
                                return false;
                            if (x < right)
                                Add(y, x, a, b);
                            return true;
                        }))
                        return false;
            return true;
        };

    size_t cKnotUsed = 0;
    const auto Sample = [&](PXC_ROW& Row, int x, BYTE& byPrevAlpha, double kCoverage) noexcept
        {
            const auto byAlpha = BYTE(std::clamp(kCoverage, 0., 1.) * 255 + 0.5);
            if (byAlpha == byPrevAlpha)
                return;
            if (Row.count == 0 || pKnots[cKnotUsed - 1].x < x - 1)
            {
                pKnots[cKnotUsed++] = { x - 1, byPrevAlpha };
                ++Row.count;
            }
            pKnots[cKnotUsed++] = { x, byAlpha };
            ++Row.count;
            byPrevAlpha = byAlpha;
        };

    if (bDense)
    {
        const auto pDeltas = (double*)pDelta;
        ZeroMemory(pDeltas, cbDelta);
        if (!Accumulate([&](int y, int x, double a, double b) noexcept
            {
                const size_t i = size_t(y - top) * width + size_t(x - left);
                pDeltas[i] += a;
                pDeltas[i + 1] += b;
            }))
            return WGXERR_BUILD_FAILED;
        for (int y = 0; y < height; ++y)
        {
            auto& Row = pRows[y];
            Row.first = cKnotUsed;
            double kCoverage = 0;
            BYTE byPrevAlpha = 0;
            for (int x = 1; x + 1 < width; ++x)
            {
                kCoverage += pDeltas[size_t(y) * width + x];
                Sample(Row, left + x, byPrevAlpha, kCoverage);
            }
            Sample(Row, right, byPrevAlpha, 0);
        }
    }
    else
    {
        const auto pDeltas = (PXC_DELTA*)pDelta;
        size_t cDeltas = 0;
        if (!Accumulate([&](int y, int x, double dA, double dB)
            {
                pDeltas[cDeltas++] = { y, x, dA };
                if (dB != 0 && x + 1 < right)
                    pDeltas[cDeltas++] = { y, x + 1, dB };
            }))
            return WGXERR_BUILD_FAILED;
        std::sort(pDeltas, pDeltas + cDeltas, [](const PXC_DELTA& a, const PXC_DELTA& b) noexcept
            { return a.y == b.y ? a.x < b.x : a.y < b.y; });
        for (size_t i = 0; i < cDeltas;)
        {
            const int y = pDeltas[i].y;
            auto& Row = pRows[size_t(y - top)];
            Row.first = cKnotUsed;
            double kCoverage = 0;
            BYTE byPrevAlpha = 0;
            while (i < cDeltas && y == pDeltas[i].y)
            {
                const int x = pDeltas[i].x;
                do { kCoverage += pDeltas[i++].Value; }
                while (i < cDeltas && y == pDeltas[i].y && x == pDeltas[i].x);
                Sample(Row, x, byPrevAlpha, kCoverage);
            }
            Sample(Row, right, byPrevAlpha, 0);
        }
    }

    size_t cPatch = 0;
    if (!PxcBuildPatch(pRows, pKnots, cRow, pPatches, cPatchCap, pFlatPrev, pFlatCur, cPatch))
        return WGXERR_BUILD_FAILED;

    hr = pHost->TslReserveVertex((UINT)Mesh.vVertex.size());
    if (FAILED(hr))
        return hr;
    hr = pHost->TslReserveIndex(UINT(cPatch * 6));
    if (FAILED(hr))
        return hr;

    const auto idxBase = pHost->TslGetVertexCount();
    auto idxVertex = idxBase;

    const auto Vertex = [&](int x, size_t y, BYTE byAlpha) noexcept
        {
            pHost->TslAppendVertex(
                float(x) + 0.5f,
                float(top + (int)y) + 0.5f,
                byAlpha / 255.f);
            return idxVertex++;
        };

    size_t cOld = 0, cNew = 0;
    size_t y0 = size_t(-1), y1 = size_t(-1), idxCursor = 0;
    PXC_ENTRY LastTop{ INT_MIN, 0 };
    for (size_t k = 0; k < cPatch; ++k)
    {
        const auto& p = pPatches[k];
        VertexId tl, tr, bl, br;
        if (p.extended)
        {
            tl = Vertex(p.left, p.top, p.tl);
            tr = Vertex(p.right, p.top, p.tr);
            bl = Vertex(p.left, p.bottom, p.bl);
            br = Vertex(p.right, p.bottom, p.br);
        }
        else
        {
            if (p.top != y0)
            {
                std::swap(pOldBottom, pNewBottom);
                std::swap(cOld, cNew);
                cNew = 0;
                if (p.top != y1)
                    cOld = 0;
                y0 = p.top;
                y1 = p.bottom;
                idxCursor = 0;
                LastTop.x = INT_MIN;
            }
            const auto Upper = [&](int x, BYTE byAlpha) noexcept
                {
                    if (LastTop.x != x)
                    {
                        while (idxCursor < cOld && pOldBottom[idxCursor].x < x)
                            ++idxCursor;
                        LastTop = { x, idxCursor < cOld && pOldBottom[idxCursor].x == x ?
                            pOldBottom[idxCursor].id : Vertex(x, y0, byAlpha) };
                    }
                    return LastTop.id;
                };
            const auto Lower = [&](int x, BYTE byAlpha) noexcept
                {
                    if (cNew == 0 || pNewBottom[cNew - 1].x != x)
                        pNewBottom[cNew++] = { x, Vertex(x, y1, byAlpha) };
                    return pNewBottom[cNew - 1].id;
                };
            tl = Upper(p.left, p.tl);
            tr = Upper(p.right, p.tr);
            bl = Lower(p.left, p.bl);
            br = Lower(p.right, p.br);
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
