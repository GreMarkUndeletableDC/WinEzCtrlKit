#pragma once
#ifndef ECK_INCLUDE_KW_TESS
#define ECK_INCLUDE_KW_TESS 1
#endif

#include "KwDefine.h"

ECK_NAMESPACE_BEGIN
KW2D_NAMESPACE_BEGIN
enum class PathType : BYTE
{
    None = 0,
    // -- 图形指令

    // 直线，录制一个终点
    GmLine = 1 << 0,
    // 三次贝塞尔曲线，录制两个控点和终点，具有如下形式
    // Point: |    P0   |   P1   |   P2   |   P3   |
    // Type:  | Unknown | Bezier | Bezier | Bezier |
    GmBezier = 1 << 1,
    GmMask = GmLine | GmBezier,

    // -- 子图形端点

    // 子图形起点，BeginFigure创建此点
    FgBegin = 1 << 2,
    // 子图形终点
    FgEnd = 1 << 3,
    // 在子图形起点设置，指示子图形是实心的，填充时应忽略不含此标志的子图形
    FgFill = 1 << 4,
    // 在子图形终点设置，指示子图形闭合，一般情况下，此标志仅影响描边
    FgClose = 1 << 5,
    FgMask = FgBegin | FgClose | FgFill | FgEnd,

    // -- 笔划
    // 以下标志在每个点（贝塞尔曲线的三个点标志相同）设置
    // 子图形的第一点不设置联接标志，第二点设置但通常无意义

    // D2D1_PATH_SEGMENT_NONE，由外部指定联接和笔划
    SgDefault = 0,
    // D2D1_PATH_SEGMENT_FORCE_UNSTROKED，描边时应忽略含此标志的段
    SgUnstroked = 1 << 6,
    // D2D1_PATH_SEGMENT_FORCE_ROUND_LINE_JOIN，描边时应使用圆形联接
    SgRoundJoin = 1 << 7,
    SgMask = SgDefault | SgUnstroked | SgRoundJoin,
};
ECK_ENUM_BIT_FLAGS(PathType);

enum class FillType : BYTE
{
    Winding,
    Alternate
};

enum class TessellationMode : BYTE
{
    MilAliased,
    MilAntiAlias,
    // 抗锯齿，细分器应调用TslAppendRawExtrusionVertex输出保距外推信息
    MilRawExtrusion,
    // 抗锯齿，细分器通过计算覆盖率输出一系列互不重叠的轴对齐矩形
    MilPixelCoverage,

    SkiaAliased,
    SkiaAntiAlias,
};

struct RawExtrusionVertex
{
    Kw::Vector2 pt;
    Kw::Vector2 veExtrusion;
    float kCoverage;
};

// 提供访问多边形路径数据以及录制顶点和索引的能力，此接口由路径数据提供者实现。
// 细分器向接口输出带索引的三角形列表，三角形绕序不确定，因此渲染时应禁用面剔除
struct ITessellationHost
{
    virtual ~ITessellationHost() = default;

    virtual bool PaIsEmpty() noexcept = 0;
    virtual FillType PaGetFillType() noexcept = 0;
    virtual HRESULT PaGetFlattenData(
        _Outptr_opt_ const Kw::Vector2** ppt,
        _Outptr_opt_ const PathType** ppeType,
        _Out_ UINT* pcPoint) noexcept = 0;
    virtual HRESULT PaGetBounds(_Out_ Kw::Rect* prc) noexcept = 0;

    // 即将追加指定数量个顶点
    virtual HRESULT TslReserveVertex(UINT cAdditional) noexcept = 0;
    // 即将追加指定数量个索引
    virtual HRESULT TslReserveIndex(UINT cAdditional) noexcept = 0;
    virtual void TslAppendVertex(float x, float y, float kAlpha) noexcept = 0;
    virtual void TslAppendTriangle(UINT i0, UINT i1, UINT i2) noexcept = 0;
    virtual UINT TslGetVertexCount() noexcept = 0;

    virtual void TslAppendRawExtrusionVertex(const RawExtrusionVertex& v) noexcept {}

    virtual float TslGetAntiAliasBandWidth() noexcept { return 1.f; }

    // 细分器请求一段内存；
    // 此方法必须实现，分配的内存最低对齐到8字节；
    // 返回的内存在Host生命周期内保持有效，每次调用此方法先前分配的内存都不再可用
    virtual void* TslWorkBuffer(size_t cb) noexcept = 0;

    // 细分器请求一段小型内存；
    // 此方法必须实现，分配的内存最低对齐到8字节；
    // bFreeable为true时，细分器可能调用TslMemoryFree释放此内存
    virtual void* TslMemoryAllocate(size_t cb, bool bFreeable) = 0;
    virtual void TslMemoryFree(void* p, size_t cb) = 0;
};

HRESULT TessellateGeometry(
    _In_ ITessellationHost* pHost,
    TessellationMode eMode = TessellationMode::MilAntiAlias) noexcept;
KW2D_NAMESPACE_END
ECK_NAMESPACE_END