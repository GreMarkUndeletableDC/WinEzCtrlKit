#pragma once
#include "CUnknown.h"
#include "Utility.h"
#include "CTrivialBuffer.h"
#include "KwFlatten.h"
#include "IGeometrySinkTransformer.h"
#include "ITessellationHost.h"

ECK_NAMESPACE_BEGIN
ECK_KW2D_NAMESPACE_BEGIN
class CGeometryPath final : public CUnknown<CGeometryPath,
    ID2D1SimplifiedGeometrySink,
    IGeometrySinkTransformer>
{
public:
    struct PORTABLE_DATA
    {
        CTrivialBuffer<Vector2> vPoint{};
        CTrivialBuffer<PathType> vType{};
        Rect rcBounds{};
        float fTolerance{};
        BYTE eFillMode{ D2D1_FILL_MODE_WINDING };
        bool bBoundsValid{ false };

        // 与CGeometryPath::Stream相同，调用方负责设置填充模式
        void Stream(_In_ ID2D1SimplifiedGeometrySink* pSink) const noexcept
        {
            CGeometryPath::Stream(vPoint.ToSpan(), vType.ToSpan(), pSink);
        }
    };
private:
    CTrivialBuffer<Vector2> m_vPoint{};
    CTrivialBuffer<PathType> m_vType{};
    Vector2 m_ptOffset{};
    PathType m_eSegFlags{ PathType::SgDefault };
    BYTE m_eFillMode{ D2D1_FILL_MODE_WINDING };
    // 指定贝塞尔曲线展平生成的线段以何种方式联接
    PathType m_eBezierSegFlags{ PathType::SgDefault };
    // 设为TRUE使用m_eBezierSegFlags
    bool m_bUseBezierSegFlags{};
    bool m_bHasBezier{};
    bool m_bTranslate{};
    bool m_bInFigure{};
    bool m_bClosed{};
    bool m_bInvalidSequence{};

    static constexpr PathType PathSegmentToPathType(D2D1_PATH_SEGMENT eFlags) noexcept
    {
        auto eType = PathType::SgDefault;
        if ((UINT)eFlags & D2D1_PATH_SEGMENT_FORCE_UNSTROKED)
            eType |= PathType::SgUnstroked;
        if ((UINT)eFlags & D2D1_PATH_SEGMENT_FORCE_ROUND_LINE_JOIN)
            eType |= PathType::SgRoundJoin;
        return eType;
    }

    static constexpr D2D1_PATH_SEGMENT PathTypeToPathSegment(PathType eType) noexcept
    {
        UINT uFlags = D2D1_PATH_SEGMENT_NONE;
        if (IsBitSet(eType, PathType::SgUnstroked))
            uFlags |= D2D1_PATH_SEGMENT_FORCE_UNSTROKED;
        if (IsBitSet(eType, PathType::SgRoundJoin))
            uFlags |= D2D1_PATH_SEGMENT_FORCE_ROUND_LINE_JOIN;
        return (D2D1_PATH_SEGMENT)uFlags;
    }

    bool ValidateState() noexcept
    {
        if (m_bClosed || !m_bInFigure)
        {
            m_bInvalidSequence = true;
            return false;
        }
        return true;
    }
public:
    STDMETHOD_(void, SetFillMode)(D2D1_FILL_MODE eFillMode) override
    {
        if (!m_bClosed)
            m_eFillMode = (BYTE)eFillMode;
    }

    STDMETHOD_(void, SetSegmentFlags)(D2D1_PATH_SEGMENT eSegOpt) override
    {
        if (!m_bClosed)
            m_eSegFlags = PathSegmentToPathType(eSegOpt);
    }

    STDMETHOD_(void, BeginFigure)(D2D1_POINT_2F ptStart, D2D1_FIGURE_BEGIN eOpt) override
    {
        if (m_bClosed || m_bInFigure)
        {
            m_bInvalidSequence = true;
            return;
        }
        m_bInFigure = true;

        if (m_bTranslate)
            m_vPoint.PushBack({ ptStart.x + m_ptOffset.x, ptStart.y + m_ptOffset.y });
        else
            m_vPoint.PushBack({ ptStart.x, ptStart.y });

        if (eOpt == D2D1_FIGURE_BEGIN_FILLED)
            m_vType.PushBack(PathType::FgBegin | PathType::FgFill);
        else
            m_vType.PushBack(PathType::FgBegin);
    }

    STDMETHOD_(void, AddLines)(_In_reads_(cPt) CONST D2D1_POINT_2F* ppt, UINT32 cPt) override
    {
        if (!cPt || !ValidateState())
            return;
        const auto pNew = m_vPoint.PushBackSize(cPt);
        memcpy(pNew, ppt, cPt * sizeof(D2D1_POINT_2F));
        if (m_bTranslate)
        {
            EckCounter(cPt, i)
                pNew[i] += m_ptOffset;
        }
        m_vType.PushBackMultiple(PathType::GmLine | m_eSegFlags, cPt);
    }

    STDMETHOD_(void, AddBeziers)(_In_reads_(cBezier)
        CONST D2D1_BEZIER_SEGMENT* pBezier, UINT32 cBezier) override
    {
        if (!cBezier || !ValidateState())
            return;
        m_bHasBezier = true;
        const auto cPt = (size_t)cBezier * 3;
        const auto pNew = m_vPoint.PushBackSize(cPt);
        memcpy(pNew, pBezier, cPt * sizeof(Vector2));
        if (m_bTranslate)
        {
            EckCounter(cPt, i)
                pNew[i] += m_ptOffset;
        }
        m_vType.PushBackMultiple(PathType::GmBezier | m_eSegFlags, cPt);
    }

    STDMETHOD_(void, EndFigure)(D2D1_FIGURE_END eFigureEnd) override
    {
        if (m_bClosed || !m_bInFigure)
        {
            m_bInvalidSequence = true;
            return;
        }
        m_bInFigure = false;
        if (!m_vType.IsEmpty())
        {
            auto eType = PathType::FgEnd;
            if (eFigureEnd == D2D1_FIGURE_END_CLOSED)
                eType |= PathType::FgClose;
            m_vType.Back() |= eType;
        }
    }

    STDMETHOD(Close)() override
    {
        if (m_bClosed)
            return E_FAIL;
        m_bClosed = true;
        return (m_bInFigure || m_bInvalidSequence) ? E_FAIL : S_OK;
    }

    STDMETHOD(GstSetSink)(ID2D1SimplifiedGeometrySink* pSink) override { return E_NOTIMPL; }
    STDMETHOD(GstGetSink)(ID2D1SimplifiedGeometrySink** ppSink) override
    {
        *ppSink = nullptr;
        return E_NOTIMPL;
    }

    STDMETHOD(GstEnableTransform)(bool b) override { return E_NOTIMPL; }
    STDMETHOD(GstIsTransformEnabled)(bool* pIsEnabled) override { return E_NOTIMPL; }
    STDMETHOD(GstSetMatrix)(const D2D1_MATRIX_3X2_F* pMatrix) override { return E_NOTIMPL; }

    STDMETHOD(GstEnableOffset)(bool b) override
    {
        m_bTranslate = b;
        return S_OK;
    }
    STDMETHOD(GstIsOffsetEnabled)(bool* pIsEnabled) override
    {
        *pIsEnabled = m_bTranslate;
        return S_OK;
    }
    STDMETHOD(GstSetOffset)(float dx, float dy) override
    {
        m_ptOffset = { dx,dy };
        return S_OK;
    }

    // 将裸路径数据写入D2D简单几何接收器
    static void Stream(
        std::span<const Vector2> spPoint,
        std::span<const PathType> spType,
        _In_ ID2D1SimplifiedGeometrySink* pSink) noexcept
    {
        if (spPoint.size() != spType.size())
            return;
        EckCounter(spType.size(), i)
            if ((spType[i] & (PathType::FgBegin | PathType::GmMask)) == PathType::GmBezier)
            {
                if (!i || spType.size() - i < 3)
                    return;
                i += 2;
            }

        PathType eLastSegFlags = PathType::SgDefault;
        pSink->SetSegmentFlags(D2D1_PATH_SEGMENT_NONE);
        EckCounter(spPoint.size(), i)
        {
            const D2D1_POINT_2F pt{ spPoint[i].x, spPoint[i].y };
            auto eType = spType[i];
            if (IsBitSet(eType, PathType::FgBegin))
                if (IsBitSet(eType, PathType::FgFill))
                    pSink->BeginFigure(pt, D2D1_FIGURE_BEGIN_FILLED);
                else
                    pSink->BeginFigure(pt, D2D1_FIGURE_BEGIN_HOLLOW);
            else
            {
                const auto eSegFlags = eType & PathType::SgMask;
                if (eSegFlags != eLastSegFlags)
                {
                    eLastSegFlags = eSegFlags;
                    pSink->SetSegmentFlags(PathTypeToPathSegment(eSegFlags));
                }

                switch (eType & PathType::GmMask)
                {
                case PathType::GmLine:
                    pSink->AddLines(&pt, 1);
                    break;
                case PathType::GmBezier:
                {
                    const auto& pt2 = spPoint[i + 1];
                    const auto& pt3 = spPoint[i + 2];
                    const D2D1_BEZIER_SEGMENT Bezier{ pt, { pt2.x, pt2.y }, { pt3.x, pt3.y } };
                    pSink->AddBeziers(&Bezier, 1);
                    i += 2;
                    eType = spType[i];
                    break;
                }
                }
            }

            if (IsBitSet(eType, PathType::FgEnd))
                if (IsBitSet(eType, PathType::FgClose))
                    pSink->EndFigure(D2D1_FIGURE_END_CLOSED);
                else
                    pSink->EndFigure(D2D1_FIGURE_END_OPEN);
        }
    }

    // 将路径内容写入D2D简单几何接收器
    // WARNING D2D实现要求在第一次BeginFigure前设置填充模式，此工作由调用方负责
    void Stream(_In_ ID2D1SimplifiedGeometrySink* pSink) const noexcept
    {
        Stream(m_vPoint.ToSpan(), m_vType.ToSpan(), pSink);
    }

    void Flatten(
        Eck_Append_buffer_ CTrivialBuffer<Vector2>& vPoint,
        Eck_Append_buffer_ CTrivialBuffer<PathType>& vType,
        float fTolerance = DefaultTolerance) const noexcept
    {
        if (m_vPoint.IsEmpty() || m_vPoint.Size() != m_vType.Size())
            return;
        const auto cInitial = vPoint.Size();
        EckCounter(m_vPoint.Size(), i)
        {
            const auto eType = m_vType[i];
            if ((eType & (PathType::FgBegin | PathType::GmMask)) == PathType::GmBezier)
            {
                if (!i || m_vPoint.Size() - i < 3)
                {
                    vPoint.ReSize(cInitial);
                    vType.ReSize(cInitial);
                    return;
                }

                const auto cOld = vPoint.Size();
                vPoint.PopBack();// 移除起点，展平器会重复输出
                CHfdCubicBezier::Flatten(
                    vPoint,
                    m_vPoint[i - 1],
                    m_vPoint[i + 0],
                    m_vPoint[i + 1],
                    m_vPoint[i + 2],
                    fTolerance);

                const auto eBezierType = (eType & ~PathType::GmBezier) | PathType::GmLine;
                const auto eNewType = (m_bUseBezierSegFlags ?
                    ((eBezierType & ~PathType::SgMask) | m_eBezierSegFlags) :
                    eBezierType);

                vType.PushBackMultiple(eNewType, vPoint.Size() - cOld);
                if (m_bUseBezierSegFlags)// 第一个点仍继承贝塞尔曲线的原联接标志
                    vType[cOld] = eBezierType;

                // 如果贝塞尔曲线终点是子图形终点，则复制它的标志
                if (IsBitSet(m_vType[i + 2], PathType::FgEnd))
                    vType.Back() |= (m_vType[i + 2] & PathType::FgMask);
                i += 2;// 跳过本段使用的3个点
            }
            else
            {
                vPoint.PushBack(m_vPoint[i]);
                vType.PushBack(eType);
            }
        }
    }

    // 函数清除Data的内容
    void Flatten(
        PORTABLE_DATA& Data,
        float fTolerance = DefaultTolerance) const noexcept
    {
        Data.fTolerance = fTolerance;
        Data.eFillMode = m_eFillMode;
        Data.bBoundsValid = false;
        if (m_vPoint.IsEmpty() || m_vPoint.Size() != m_vType.Size())
        {
            Data.vPoint.Clear();
            Data.vType.Clear();
        }
        else if (HasBezier())
        {
            Data.vPoint.Clear();
            Data.vType.Clear();
            Flatten(Data.vPoint, Data.vType, Data.fTolerance);
        }
        else
        {
            Data.vPoint = m_vPoint;
            Data.vType = m_vType;
        }
    }

    EckInlineNdCe D2D1_FILL_MODE GetFillMode() const noexcept { return (D2D1_FILL_MODE)m_eFillMode; }
    EckInlineNdCe D2D1_PATH_SEGMENT GetSegmentFlags() const noexcept
    {
        return PathTypeToPathSegment(m_eSegFlags);
    }

    EckInlineCe void SetBezierFlattenSegmentFlags(D2D1_PATH_SEGMENT eSegOpt) noexcept
    {
        m_eBezierSegFlags = PathSegmentToPathType(eSegOpt);
    }
    EckInlineCe void SetUseBezierFlattenSegmentFlags(bool b) noexcept { m_bUseBezierSegFlags = b; }
    EckInlineNdCe bool GetUseBezierFlattenSegmentFlags() const noexcept { return m_bUseBezierSegFlags; }

    EckInlineNdCe bool HasBezier() const noexcept { return m_bHasBezier; }

    EckInlineNdCe auto& GetPointList() noexcept { return m_vPoint; }
    EckInlineNdCe auto& GetTypeList() noexcept { return m_vType; }
    EckInlineNdCe auto& GetPointList() const noexcept { return m_vPoint; }
    EckInlineNdCe auto& GetTypeList() const noexcept { return m_vType; }
};

// 基于CGeometryPath的展平结果，为ITessellationHost的多边形访问部分提供默认实现
struct CGeometryPathTessellationHost :
    public CGeometryPath::PORTABLE_DATA,
    public ITessellationHost
{
    virtual ~CGeometryPathTessellationHost() = default;

    bool PaIsEmpty() noexcept override { return vPoint.IsEmpty(); }

    FillType PaGetFillType() noexcept override
    {
        return eFillMode == D2D1_FILL_MODE_ALTERNATE ? FillType::Alternate :
            FillType::Winding;
    }

    HRESULT PaGetFlattenData(
        _Outptr_opt_ const Vector2** ppt,
        _Outptr_opt_ const PathType** ppeType,
        _Out_ UINT* pcPoint) noexcept override
    {
        if (ppt)
            *ppt = vPoint.Data();
        if (ppeType)
            *ppeType = vType.Data();
        *pcPoint = (UINT)vPoint.Size();
        return S_OK;
    }

    HRESULT PaGetBounds(_Out_ Rect* prc) noexcept override
    {
        if (vPoint.IsEmpty())
        {
            *prc = {};
            return S_OK;
        }
        if (!bBoundsValid)
        {
            rcBounds = { FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX };
            for (auto& e : vPoint)
            {
                rcBounds.left = std::min(rcBounds.left, e.x);
                rcBounds.top = std::min(rcBounds.top, e.y);
                rcBounds.right = std::max(rcBounds.right, e.x);
                rcBounds.bottom = std::max(rcBounds.bottom, e.y);
            }
            bBoundsValid = true;
        }
        *prc = rcBounds;
        return S_OK;
    }
};
ECK_KW2D_NAMESPACE_END
ECK_NAMESPACE_END