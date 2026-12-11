#include "GeometryTessellator.h"
#include "WpfTessellator.h"

#include <algorithm>

ECK_MIL_TESS_NAMESPACE_BEGIN
namespace
{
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

    // -- 录制实心填充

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
            // 求右法线，对于CCW多边形，指向外部
            const GpPointR na{ a.Y, -a.X }, nb{ b.Y, -b.X };
            pExtrusion[idx] = -Normalize(na + nb);// 指向内部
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

    // -- 录制抗锯齿带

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
            // 入边外移
            const GpPointR a = Normalize(pt - Mesh.vVertex[e[(i + n - 1) % n]]);
            // 出边外移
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
        for (size_t i = 0; i < n; ++i)// 梯形发射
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
    }
    return E_INVALIDARG;
}
ECK_MIL_TESS_NAMESPACE_END
