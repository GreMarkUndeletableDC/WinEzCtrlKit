#include "pch.h"
#include "../eck/CGeometryPath.h"
#include "../eck/CMemorySet.h"

#include <array>
#include <vector>

using namespace eck;
using namespace eck::Kw;

TS_NS_BEGIN
TEST_CLASS(TsCGeometryPath)
{
private:
    // 辅助函数：验证点和类型的数量是否匹配
    void AssertPointTypeCountMatch(CGeometryPath& path)
    {
        auto& vPoint = path.GetPointList();
        auto& vType = path.GetTypeList();
        Assert::AreEqual(vPoint.Size(), vType.Size(), L"Point count should match Type count");
    }

    // 辅助函数：检查PathType是否包含指定标志
    bool HasFlag(PathType type, PathType flag)
    {
        return (static_cast<BYTE>(type) & static_cast<BYTE>(flag)) == static_cast<BYTE>(flag);
    }

    class RecordingSink final : public CUnknown<RecordingSink, ID2D1SimplifiedGeometrySink>
    {
    public:
        size_t cBegin{};
        size_t cLine{};
        size_t cBezier{};
        bool bInFigure{};
        bool bInvalidSequence{};
        D2D1_PATH_SEGMENT eSegFlags{ D2D1_PATH_SEGMENT_NONE };
        CTrivialBuffer<D2D1_FIGURE_END> vEnd{};

        STDMETHOD_(void, SetFillMode)(D2D1_FILL_MODE) override {}
        STDMETHOD_(void, SetSegmentFlags)(D2D1_PATH_SEGMENT eFlags) override { eSegFlags = eFlags; }
        STDMETHOD_(void, BeginFigure)(D2D1_POINT_2F, D2D1_FIGURE_BEGIN) override
        {
            bInvalidSequence |= bInFigure;
            bInFigure = true;
            ++cBegin;
        }
        STDMETHOD_(void, AddLines)(const D2D1_POINT_2F*, UINT32 cPt) override
        {
            bInvalidSequence |= !bInFigure;
            cLine += cPt;
        }
        STDMETHOD_(void, AddBeziers)(const D2D1_BEZIER_SEGMENT*, UINT32 cSeg) override
        {
            bInvalidSequence |= !bInFigure;
            cBezier += cSeg;
        }
        STDMETHOD_(void, EndFigure)(D2D1_FIGURE_END eEnd) override
        {
            bInvalidSequence |= !bInFigure;
            bInFigure = false;
            vEnd.PushBack(eEnd);
        }
        STDMETHOD(Close)() override
        {
            return bInvalidSequence || bInFigure ? E_FAIL : S_OK;
        }
    };

    class CoverageMesh final : public CGeometryPathTessellationHost
    {
    public:
        struct Vertex { float x, y, alpha; };
        std::vector<Vertex> vertices;
        std::vector<std::array<UINT, 3>> triangles;
        std::vector<RawExtrusionVertex> realization;
        HRESULT reserveIndexResult = S_OK;
        // 与真实 Host 一致：持有一块可复用的工作内存
        std::vector<unsigned char> workBuffer;
        unsigned char workDummy{};
        // 细分器内部对象的内存全部由这一个内存集提供：可释放的走空闲链，
        // 其余在本次细分结束后由 ClearRecord 统一回收
        CFreeableMemorySet mem{};

        CoverageMesh()
        {
            mem.SetFlags(MEMSF_ONLY_TOP_BLOCK | MEMSF_INC_BLOCK_SIZE);
        }

        void* TslWorkBuffer(size_t cb) noexcept override
        {
            if (cb == 0)
                return &workDummy;
            if (cb > workBuffer.size())
                workBuffer.resize(cb);
            return workBuffer.data();
        }

        void* TslMemoryAllocate(size_t cb, bool) override
        {
            return mem.AllocateFreeable(cb, 8);
        }

        void TslMemoryFree(void* p, size_t cb) override
        {
            mem.Free(p, cb, 8);
        }

        HRESULT TslReserveVertex(UINT) noexcept override { return S_OK; }
        HRESULT TslReserveIndex(UINT) noexcept override { return reserveIndexResult; }
        void TslAppendRawExtrusionVertex(const RawExtrusionVertex& v) noexcept override
        {
            realization.push_back(v);
            TslAppendVertex(v.pt.x + .5f * v.veExtrusion.x,
                v.pt.y + .5f * v.veExtrusion.y, v.kCoverage);
        }
        void TslAppendVertex(float x, float y, float alpha) noexcept override
        { vertices.push_back({ x, y, alpha }); }
        void TslAppendTriangle(UINT a, UINT b, UINT c) noexcept override
        { triangles.push_back({ a, b, c }); }
        UINT TslGetVertexCount() noexcept override { return (UINT)vertices.size(); }

        void Build(const CGeometryPath& path, TessellationMode mode = TessellationMode::MilPixelCoverage)
        {
            // Verify index bases when a mesh is appended to an already populated buffer.
            vertices.push_back({ 0.f, 0.f, 0.f });
            path.Flatten(*this);
            Assert::IsTrue(SUCCEEDED(TessellateGeometry(this, mode)));
            for (const auto& vertex : vertices)
            {
                Assert::IsTrue(std::isfinite(vertex.x) && std::isfinite(vertex.y));
                Assert::IsTrue(vertex.alpha >= 0.f && vertex.alpha <= 1.f);
            }
            // 细分器用 bFreeable=false 申请的对象在本次细分后失效，由宿主统一回收
            mem.ClearRecord();
        }

        float CoverageAt(float x, float y) const
        {
            const auto edge = [](const Vertex& a, const Vertex& b, float x, float y)
            { return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x); };
            const auto inside = [](const Vertex& a, const Vertex& b, float d)
            { return d > 0.f || (d == 0.f && (b.y < a.y || (b.y == a.y && b.x > a.x))); };
            float coverage = 0.f;
            unsigned hits = 0;
            for (auto indices : triangles)
            {
                for (const auto i : indices)
                    Assert::IsTrue(i > 0 && i < vertices.size());
                const auto& a = vertices[indices[0]];
                const auto* b = &vertices[indices[1]];
                const auto* c = &vertices[indices[2]];
                if (edge(a, *b, c->x, c->y) < 0.f)
                    std::swap(b, c);
                const float area = edge(a, *b, c->x, c->y);
                const float wa = edge(*b, *c, x, y), wb = edge(*c, a, x, y), wc = edge(a, *b, x, y);
                if (area > 0.f && inside(*b, *c, wa) && inside(*c, a, wb) && inside(a, *b, wc))
                {
                    ++hits;
                    coverage = (wa * a.alpha + wb * b->alpha + wc * c->alpha) / area;
                }
            }
            Assert::IsTrue(hits <= 1, L"A sample must not be blended twice");
            return coverage;
        }
    };

    static void AddRectangle(CGeometryPath& path, float left, float top, float right, float bottom,
        D2D1_FIGURE_BEGIN begin = D2D1_FIGURE_BEGIN_FILLED, bool reverse = false)
    {
        path.BeginFigure({ left, top }, begin);
        D2D1_POINT_2F points[]{ { right, top }, { right, bottom }, { left, bottom } };
        if (reverse)
            std::swap(points[0], points[2]);
        path.AddLines(points, 3);
        path.EndFigure(D2D1_FIGURE_END_CLOSED);
    }

public:
    TEST_METHOD(TestAaMesh_SkiaFallbackModes)
    {
        CGeometryPath path;
        AddRectangle(path, 0.f, 0.f, 8.f, 8.f);
        for (const auto mode : { TessellationMode::SkiaAliased, TessellationMode::SkiaAntiAlias })
        {
            CoverageMesh mesh;
            mesh.Build(path, mode);
            Assert::IsFalse(mesh.triangles.empty());
            for (const auto& tri : mesh.triangles)
                for (const auto i : tri)
                    Assert::IsTrue(i > 0 && i < mesh.vertices.size());
        }
    }

    TEST_METHOD(TestAaMesh_EmptyWindingCancellation)
    {
        CGeometryPath path;
        AddRectangle(path, 0.f, 0.f, 10.f, 8.f);
        AddRectangle(path, 0.f, 0.f, 10.f, 8.f, D2D1_FIGURE_BEGIN_FILLED, true);
        CoverageMesh mesh;
        for (const auto mode : { TessellationMode::MilAliased, TessellationMode::MilAntiAlias })
        {
            path.Flatten(mesh);
            Assert::IsTrue(SUCCEEDED(TessellateGeometry(&mesh, mode)));
            Assert::IsTrue(mesh.vertices.empty() && mesh.triangles.empty());
        }
    }

    TEST_METHOD(TestAaMesh_PropagatesReserveFailureWithoutAppending)
    {
        CGeometryPath path;
        AddRectangle(path, 0.f, 0.f, 8.f, 8.f);
        CoverageMesh mesh;
        path.Flatten(mesh);
        // 预留失败时不得追加任何几何，且返回值应反映失败
        mesh.reserveIndexResult = E_ACCESSDENIED;
        Assert::IsTrue(FAILED(TessellateGeometry(&mesh)));
        Assert::IsTrue(mesh.vertices.empty() && mesh.triangles.empty());
        mesh.reserveIndexResult = S_OK;
        Assert::IsTrue(SUCCEEDED(TessellateGeometry(&mesh, TessellationMode::MilRawExtrusion)));
    }

    TEST_METHOD(TestSetFillMode)
    {
        CGeometryPath path;

        // 测试设置WINDING填充模式
        path.SetFillMode(D2D1_FILL_MODE_WINDING);
        Assert::AreEqual((int)D2D1_FILL_MODE_WINDING, (int)path.GetFillMode());

        // 测试设置ALTERNATE填充模式
        path.SetFillMode(D2D1_FILL_MODE_ALTERNATE);
        Assert::AreEqual((int)D2D1_FILL_MODE_ALTERNATE, (int)path.GetFillMode());
    }

    TEST_METHOD(TestBeginFigure_Filled)
    {
        CGeometryPath path;
        D2D1_POINT_2F startPoint = { 10.0f, 20.0f };

        path.BeginFigure(startPoint, D2D1_FIGURE_BEGIN_FILLED);

        auto& vPoint = path.GetPointList();
        auto& vType = path.GetTypeList();

        Assert::AreEqual((size_t)1, vPoint.Size(), L"Should have 1 point after BeginFigure");
        Assert::AreEqual((size_t)1, vType.Size(), L"Should have 1 type after BeginFigure");

        // 验证点坐标
        Assert::AreEqual(10.0f, vPoint[0].x, L"X coordinate should match");
        Assert::AreEqual(20.0f, vPoint[0].y, L"Y coordinate should match");

        // 验证类型标志
        Assert::IsTrue(HasFlag(vType[0], PathType::FgBegin), L"Should have FgBegin flag");
        Assert::IsTrue(HasFlag(vType[0], PathType::FgFill), L"Should have FgFill flag");
    }

    TEST_METHOD(TestBeginFigure_Hollow)
    {
        CGeometryPath path;
        D2D1_POINT_2F startPoint = { 30.0f, 40.0f };

        path.BeginFigure(startPoint, D2D1_FIGURE_BEGIN_HOLLOW);

        auto& vType = path.GetTypeList();

        // 验证类型标志
        Assert::IsTrue(HasFlag(vType[0], PathType::FgBegin), L"Should have FgBegin flag");
        Assert::IsFalse(HasFlag(vType[0], PathType::FgFill), L"Should NOT have FgFill flag");
    }

    TEST_METHOD(TestAddLines_NoSegmentFlags)
    {
        CGeometryPath path;
        D2D1_POINT_2F startPoint = { 0.0f, 0.0f };
        path.BeginFigure(startPoint, D2D1_FIGURE_BEGIN_FILLED);

        D2D1_POINT_2F points[] = {
            { 10.0f, 10.0f },
            { 20.0f, 20.0f },
            { 30.0f, 30.0f }
        };

        path.AddLines(points, 3);

        auto& vPoint = path.GetPointList();
        auto& vType = path.GetTypeList();

        Assert::AreEqual((size_t)4, vPoint.Size(), L"Should have 4 points total (1 start + 3 lines)");
        AssertPointTypeCountMatch(path);

        // 验证所有添加的线段都有GmLine标志
        for (size_t i = 1; i < vType.Size(); ++i)
        {
            Assert::IsTrue(HasFlag(vType[i], PathType::GmLine), L"Line segment should have GmLine flag");
        }

        // 验证点坐标
        Assert::AreEqual(10.0f, vPoint[1].x);
        Assert::AreEqual(20.0f, vPoint[2].x);
        Assert::AreEqual(30.0f, vPoint[3].x);
    }

    TEST_METHOD(TestAddLines_WithUnstrokedSegmentFlag)
    {
        CGeometryPath path;
        D2D1_POINT_2F startPoint = { 0.0f, 0.0f };
        path.BeginFigure(startPoint, D2D1_FIGURE_BEGIN_FILLED);

        path.SetSegmentFlags(D2D1_PATH_SEGMENT_FORCE_UNSTROKED);

        D2D1_POINT_2F points[] = { { 10.0f, 10.0f } };
        path.AddLines(points, 1);

        auto& vType = path.GetTypeList();

        // 验证段标志
        Assert::IsTrue(HasFlag(vType[1], PathType::GmLine), L"Should have GmLine flag");
        Assert::IsTrue(HasFlag(vType[1], PathType::SgUnstroked), L"Should have SgUnstroked flag");
    }

    TEST_METHOD(TestAddLines_WithRoundJoinSegmentFlag)
    {
        CGeometryPath path;
        D2D1_POINT_2F startPoint = { 0.0f, 0.0f };
        path.BeginFigure(startPoint, D2D1_FIGURE_BEGIN_FILLED);

        path.SetSegmentFlags(D2D1_PATH_SEGMENT_FORCE_ROUND_LINE_JOIN);

        D2D1_POINT_2F points[] = { { 10.0f, 10.0f } };
        path.AddLines(points, 1);

        auto& vType = path.GetTypeList();

        // 验证段标志
        Assert::IsTrue(HasFlag(vType[1], PathType::GmLine), L"Should have GmLine flag");
        Assert::IsTrue(HasFlag(vType[1], PathType::SgRoundJoin), L"Should have SgRoundJoin flag");
    }

    TEST_METHOD(TestAddBeziers)
    {
        CGeometryPath path;
        D2D1_POINT_2F startPoint = { 0.0f, 0.0f };
        path.BeginFigure(startPoint, D2D1_FIGURE_BEGIN_FILLED);

        D2D1_BEZIER_SEGMENT beziers[] = {
            { { 10.0f, 10.0f }, { 20.0f, 20.0f }, { 30.0f, 30.0f } },
            { { 40.0f, 40.0f }, { 50.0f, 50.0f }, { 60.0f, 60.0f } }
        };

        path.AddBeziers(beziers, 2);

        auto& vPoint = path.GetPointList();
        auto& vType = path.GetTypeList();

        // 1个起点 + 2个贝塞尔曲线(每个3个点) = 7个点
        Assert::AreEqual((size_t)7, vPoint.Size(), L"Should have 7 points total");
        AssertPointTypeCountMatch(path);

        // 验证所有贝塞尔曲线点都有GmBezier标志
        for (size_t i = 1; i < vType.Size(); ++i)
        {
            Assert::IsTrue(HasFlag(vType[i], PathType::GmBezier), L"Bezier point should have GmBezier flag");
        }

        // 验证点坐标
        Assert::AreEqual(10.0f, vPoint[1].x);
        Assert::AreEqual(30.0f, vPoint[3].x);
        Assert::AreEqual(60.0f, vPoint[6].x);
    }

    TEST_METHOD(TestAddBeziers_WithSegmentFlags)
    {
        CGeometryPath path;
        D2D1_POINT_2F startPoint = { 0.0f, 0.0f };
        path.BeginFigure(startPoint, D2D1_FIGURE_BEGIN_FILLED);

        path.SetSegmentFlags(D2D1_PATH_SEGMENT_FORCE_UNSTROKED);

        D2D1_BEZIER_SEGMENT beziers[] = {
            { { 10.0f, 10.0f }, { 20.0f, 20.0f }, { 30.0f, 30.0f } }
        };

        path.AddBeziers(beziers, 1);

        auto& vType = path.GetTypeList();

        // 验证所有3个贝塞尔曲线点都有正确的标志
        for (size_t i = 1; i <= 3; ++i)
        {
            Assert::IsTrue(HasFlag(vType[i], PathType::GmBezier), L"Should have GmBezier flag");
            Assert::IsTrue(HasFlag(vType[i], PathType::SgUnstroked), L"Should have SgUnstroked flag");
        }
    }

    TEST_METHOD(TestEndFigure_Open)
    {
        CGeometryPath path;
        D2D1_POINT_2F startPoint = { 0.0f, 0.0f };
        path.BeginFigure(startPoint, D2D1_FIGURE_BEGIN_FILLED);

        D2D1_POINT_2F points[] = { { 10.0f, 10.0f } };
        path.AddLines(points, 1);

        path.EndFigure(D2D1_FIGURE_END_OPEN);

        auto& vType = path.GetTypeList();

        // 最后一个点应该有FgEnd标志但没有FgClose标志
        Assert::IsTrue(HasFlag(vType.Back(), PathType::FgEnd), L"Last point should have FgEnd flag");
        Assert::IsFalse(HasFlag(vType.Back(), PathType::FgClose), L"Last point should NOT have FgClose flag");
    }

    TEST_METHOD(TestEndFigure_Closed)
    {
        CGeometryPath path;
        D2D1_POINT_2F startPoint = { 0.0f, 0.0f };
        path.BeginFigure(startPoint, D2D1_FIGURE_BEGIN_FILLED);

        D2D1_POINT_2F points[] = { { 10.0f, 10.0f } };
        path.AddLines(points, 1);

        path.EndFigure(D2D1_FIGURE_END_CLOSED);

        auto& vType = path.GetTypeList();

        // 最后一个点应该同时有FgEnd和FgClose标志
        Assert::IsTrue(HasFlag(vType.Back(), PathType::FgEnd), L"Last point should have FgEnd flag");
        Assert::IsTrue(HasFlag(vType.Back(), PathType::FgClose), L"Last point should have FgClose flag");
    }

    TEST_METHOD(TestComplexPath_MixedSegments)
    {
        CGeometryPath path;

        // 第一个子图形：实心、闭合
        path.BeginFigure({ 0.0f, 0.0f }, D2D1_FIGURE_BEGIN_FILLED);
        D2D1_POINT_2F lines1[] = { { 10.0f, 0.0f }, { 10.0f, 10.0f }, { 0.0f, 10.0f } };
        path.AddLines(lines1, 3);
        path.EndFigure(D2D1_FIGURE_END_CLOSED);

        // 第二个子图形：空心、开放
        path.BeginFigure({ 20.0f, 20.0f }, D2D1_FIGURE_BEGIN_HOLLOW);
        D2D1_BEZIER_SEGMENT bezier = { { 25.0f, 20.0f }, { 30.0f, 25.0f }, { 30.0f, 30.0f } };
        path.AddBeziers(&bezier, 1);
        path.EndFigure(D2D1_FIGURE_END_OPEN);

        path.Close();

        auto& vPoint = path.GetPointList();
        auto& vType = path.GetTypeList();

        AssertPointTypeCountMatch(path);

        // 验证第一个子图形的起点
        Assert::IsTrue(HasFlag(vType[0], PathType::FgBegin), L"First figure start should have FgBegin");
        Assert::IsTrue(HasFlag(vType[0], PathType::FgFill), L"First figure should be filled");

        // 验证第一个子图形的终点
        Assert::IsTrue(HasFlag(vType[3], PathType::FgEnd), L"First figure end should have FgEnd");
        Assert::IsTrue(HasFlag(vType[3], PathType::FgClose), L"First figure should be closed");

        // 验证第二个子图形的起点
        Assert::IsTrue(HasFlag(vType[4], PathType::FgBegin), L"Second figure start should have FgBegin");
        Assert::IsFalse(HasFlag(vType[4], PathType::FgFill), L"Second figure should be hollow");

        // 验证第二个子图形包含贝塞尔曲线
        Assert::IsTrue(HasFlag(vType[5], PathType::GmBezier), L"Should have bezier segment");

        // 验证第二个子图形的终点
        Assert::IsTrue(HasFlag(vType[7], PathType::FgEnd), L"Second figure end should have FgEnd");
        Assert::IsFalse(HasFlag(vType[7], PathType::FgClose), L"Second figure should be open");
    }

    TEST_METHOD(TestOffsetTransform)
    {
        CGeometryPath path;

        // 启用偏移
        path.GstEnableOffset(true);
        path.GstSetOffset(5.0f, 10.0f);

        bool isEnabled = false;
        path.GstIsOffsetEnabled(&isEnabled);
        Assert::IsTrue(isEnabled, L"Offset should be enabled");

        // 添加点
        path.BeginFigure({ 0.0f, 0.0f }, D2D1_FIGURE_BEGIN_FILLED);
        D2D1_POINT_2F points[] = { { 10.0f, 20.0f } };
        path.AddLines(points, 1);

        auto& vPoint = path.GetPointList();

        // 验证点已被偏移
        Assert::AreEqual(5.0f, vPoint[0].x, 0.001f, L"Start X should be offset");
        Assert::AreEqual(10.0f, vPoint[0].y, 0.001f, L"Start Y should be offset");
        Assert::AreEqual(15.0f, vPoint[1].x, 0.001f, L"Line X should be offset");
        Assert::AreEqual(30.0f, vPoint[1].y, 0.001f, L"Line Y should be offset");
    }

    TEST_METHOD(TestOffsetTransform_Bezier)
    {
        CGeometryPath path;

        // 启用偏移
        path.GstEnableOffset(true);
        path.GstSetOffset(2.0f, 3.0f);

        path.BeginFigure({ 0.0f, 0.0f }, D2D1_FIGURE_BEGIN_FILLED);

        D2D1_BEZIER_SEGMENT bezier = { { 10.0f, 10.0f }, { 20.0f, 20.0f }, { 30.0f, 30.0f } };
        path.AddBeziers(&bezier, 1);

        auto& vPoint = path.GetPointList();

        // 验证贝塞尔曲线的所有控制点都被偏移
        Assert::AreEqual(12.0f, vPoint[1].x, 0.001f, L"Bezier control point 1 X should be offset");
        Assert::AreEqual(13.0f, vPoint[1].y, 0.001f, L"Bezier control point 1 Y should be offset");
        Assert::AreEqual(22.0f, vPoint[2].x, 0.001f, L"Bezier control point 2 X should be offset");
        Assert::AreEqual(23.0f, vPoint[2].y, 0.001f, L"Bezier control point 2 Y should be offset");
        Assert::AreEqual(32.0f, vPoint[3].x, 0.001f, L"Bezier end point X should be offset");
        Assert::AreEqual(33.0f, vPoint[3].y, 0.001f, L"Bezier end point Y should be offset");
    }

    TEST_METHOD(TestSegmentFlags_Multiple)
    {
        CGeometryPath path;
        path.BeginFigure({ 0.0f, 0.0f }, D2D1_FIGURE_BEGIN_FILLED);

        // 添加默认段
        path.SetSegmentFlags(D2D1_PATH_SEGMENT_NONE);
        D2D1_POINT_2F pt1[] = { { 10.0f, 10.0f } };
        path.AddLines(pt1, 1);

        // 添加不描边段
        path.SetSegmentFlags(D2D1_PATH_SEGMENT_FORCE_UNSTROKED);
        D2D1_POINT_2F pt2[] = { { 20.0f, 20.0f } };
        path.AddLines(pt2, 1);

        // 添加圆角联接段
        path.SetSegmentFlags(D2D1_PATH_SEGMENT_FORCE_ROUND_LINE_JOIN);
        D2D1_POINT_2F pt3[] = { { 30.0f, 30.0f } };
        path.AddLines(pt3, 1);

        auto& vType = path.GetTypeList();

        // 验证第一个段（默认）
        Assert::IsFalse(HasFlag(vType[1], PathType::SgUnstroked), L"First segment should not have SgUnstroked");
        Assert::IsFalse(HasFlag(vType[1], PathType::SgRoundJoin), L"First segment should not have SgRoundJoin");

        // 验证第二个段（不描边）
        Assert::IsTrue(HasFlag(vType[2], PathType::SgUnstroked), L"Second segment should have SgUnstroked");

        // 验证第三个段（圆角联接）
        Assert::IsTrue(HasFlag(vType[3], PathType::SgRoundJoin), L"Third segment should have SgRoundJoin");
    }

    TEST_METHOD(TestSinglePointFigure_Closed)
    {
        CGeometryPath path;
        path.BeginFigure({ 0.f, 0.f }, D2D1_FIGURE_BEGIN_FILLED);
        path.EndFigure(D2D1_FIGURE_END_CLOSED);

        auto& vPoint = path.GetPointList();
        auto& vType = path.GetTypeList();
        Assert::AreEqual((size_t)1, vPoint.Size());
        Assert::IsTrue(HasFlag(vType[0], PathType::FgBegin));
        Assert::IsTrue(HasFlag(vType[0], PathType::FgEnd));
        Assert::IsTrue(HasFlag(vType[0], PathType::FgClose));
        Assert::IsFalse(HasFlag(vType[0], PathType::GmLine));
    }

    TEST_METHOD(TestSinglePointFigure_Open)
    {
        CGeometryPath path;
        path.BeginFigure({ 10.f, 20.f }, D2D1_FIGURE_BEGIN_HOLLOW);
        path.EndFigure(D2D1_FIGURE_END_OPEN);

        const auto eType = path.GetTypeList()[0];
        Assert::IsTrue(HasFlag(eType, PathType::FgBegin));
        Assert::IsTrue(HasFlag(eType, PathType::FgEnd));
        Assert::IsFalse(HasFlag(eType, PathType::FgClose));
    }

    TEST_METHOD(TestStream_SinglePointFigure)
    {
        const D2D1_FIGURE_END ends[]{ D2D1_FIGURE_END_OPEN, D2D1_FIGURE_END_CLOSED };
        for (const auto eEnd : ends)
        {
            CGeometryPath path;
            path.BeginFigure({ 10.f, 20.f }, D2D1_FIGURE_BEGIN_FILLED);
            path.EndFigure(eEnd);
            Assert::AreEqual(S_OK, path.Close());

            RecordingSink sink;
            path.Stream(&sink);
            Assert::AreEqual(S_OK, sink.Close());
            Assert::AreEqual((size_t)1, sink.cBegin);
            Assert::AreEqual((size_t)1, sink.vEnd.Size());
            Assert::AreEqual((int)eEnd, (int)sink.vEnd[0]);
            Assert::AreEqual((size_t)0, sink.cLine);
            Assert::AreEqual((size_t)0, sink.cBezier);
        }
    }

    TEST_METHOD(TestStream_MixedSinglePointFigures)
    {
        CGeometryPath path;
        path.BeginFigure({ 0.f, 0.f }, D2D1_FIGURE_BEGIN_FILLED);
        path.EndFigure(D2D1_FIGURE_END_CLOSED);
        path.BeginFigure({ 10.f, 10.f }, D2D1_FIGURE_BEGIN_HOLLOW);
        const D2D1_POINT_2F pt{ 20.f, 20.f };
        path.AddLines(&pt, 1);
        path.EndFigure(D2D1_FIGURE_END_OPEN);
        path.BeginFigure({ 30.f, 30.f }, D2D1_FIGURE_BEGIN_FILLED);
        path.EndFigure(D2D1_FIGURE_END_OPEN);
        Assert::AreEqual(S_OK, path.Close());

        CGeometryPath::PORTABLE_DATA data;
        path.Flatten(data);
        RecordingSink sink;
        data.Stream(&sink);
        Assert::AreEqual(S_OK, sink.Close());
        Assert::AreEqual((size_t)3, sink.cBegin);
        Assert::AreEqual((size_t)3, sink.vEnd.Size());
        Assert::AreEqual((size_t)1, sink.cLine);
        Assert::AreEqual((int)D2D1_FIGURE_END_CLOSED, (int)sink.vEnd[0]);
        Assert::AreEqual((int)D2D1_FIGURE_END_OPEN, (int)sink.vEnd[1]);
        Assert::AreEqual((int)D2D1_FIGURE_END_OPEN, (int)sink.vEnd[2]);
    }

    TEST_METHOD(TestFlatten_ConnectedBeziers)
    {
        CGeometryPath path;
        path.BeginFigure({ 0.f, 0.f }, D2D1_FIGURE_BEGIN_FILLED);
        const D2D1_BEZIER_SEGMENT curves[]{
            { { 1.f, 0.f }, { 2.f, 0.f }, { 3.f, 0.f } },
            { { 4.f, 0.f }, { 5.f, 0.f }, { 6.f, 0.f } },
        };
        path.AddBeziers(curves, 2);
        path.EndFigure(D2D1_FIGURE_END_CLOSED);

        CGeometryPath::PORTABLE_DATA data;
        path.Flatten(data);
        Assert::AreEqual((size_t)3, data.vPoint.Size());
        Assert::AreEqual(data.vPoint.Size(), data.vType.Size());
        Assert::AreEqual(3.f, data.vPoint[1].x);
        Assert::AreEqual(6.f, data.vPoint[2].x);
        Assert::IsTrue(HasFlag(data.vType[1], PathType::GmLine));
        Assert::IsTrue(HasFlag(data.vType[2], PathType::GmLine | PathType::FgEnd | PathType::FgClose));
    }

    TEST_METHOD(TestFlatten_OverrideKeepsFirstLineAndOriginalJoin)
    {
        CGeometryPath path;
        path.SetSegmentFlags(D2D1_PATH_SEGMENT_FORCE_UNSTROKED);
        path.SetBezierFlattenSegmentFlags(D2D1_PATH_SEGMENT_FORCE_ROUND_LINE_JOIN);
        path.SetUseBezierFlattenSegmentFlags(true);
        path.BeginFigure({ 0.f, 0.f }, D2D1_FIGURE_BEGIN_FILLED);
        const D2D1_BEZIER_SEGMENT curve{ { 0.f, 10.f }, { 10.f, 10.f }, { 10.f, 0.f } };
        path.AddBeziers(&curve, 1);
        path.EndFigure(D2D1_FIGURE_END_CLOSED);

        CGeometryPath::PORTABLE_DATA data;
        path.Flatten(data, 0.1f);
        Assert::IsTrue(data.vPoint.Size() > 2);
        Assert::AreEqual(data.vPoint.Size(), data.vType.Size());
        Assert::IsTrue(HasFlag(data.vType[1], PathType::GmLine | PathType::SgUnstroked));
        Assert::IsFalse(HasFlag(data.vType[1], PathType::SgRoundJoin));
        for (size_t i = 2; i < data.vType.Size(); ++i)
            Assert::IsTrue(HasFlag(data.vType[i], PathType::GmLine | PathType::SgRoundJoin));
        Assert::IsTrue(HasFlag(data.vType.Back(), PathType::FgEnd | PathType::FgClose));

        RecordingSink sink;
        data.Stream(&sink);
        Assert::AreEqual(S_OK, sink.Close());
        Assert::AreEqual(data.vPoint.Size() - 1, sink.cLine);
    }

    TEST_METHOD(TestStream_CombinedSegmentFlags)
    {
        CGeometryPath path;
        constexpr auto eFlags = (D2D1_PATH_SEGMENT)(D2D1_PATH_SEGMENT_FORCE_UNSTROKED |
            (UINT)D2D1_PATH_SEGMENT_FORCE_ROUND_LINE_JOIN);
        const D2D1_POINT_2F pt{ 10.f, 10.f };
        path.SetSegmentFlags(eFlags);
        path.BeginFigure({ 0.f, 0.f }, D2D1_FIGURE_BEGIN_FILLED);
        path.AddLines(&pt, 1);
        path.EndFigure(D2D1_FIGURE_END_OPEN);
        Assert::AreEqual(S_OK, path.Close());

        RecordingSink sink;
        path.Stream(&sink);
        Assert::AreEqual(S_OK, sink.Close());
        Assert::AreEqual((size_t)1, sink.cLine);
        Assert::AreEqual((int)eFlags, (int)path.GetSegmentFlags());
        Assert::AreEqual((int)eFlags, (int)sink.eSegFlags);
    }

    TEST_METHOD(TestStream_RejectsIncompleteRawData)
    {
        constexpr Kw::Vector2 points[]{ { 0.f, 0.f }, { 1.f, 1.f } };
        constexpr PathType shortTypes[]{ PathType::FgBegin };
        constexpr PathType shortBezier[]{ PathType::FgBegin, PathType::GmBezier };
        RecordingSink sink;
        CGeometryPath::Stream(points, shortTypes, &sink);
        CGeometryPath::Stream(points, shortBezier, &sink);
        Assert::AreEqual((size_t)0, sink.cBegin);
        Assert::AreEqual((size_t)0, sink.cBezier);
    }

    TEST_METHOD(TestClose_RejectsSegmentOutsideFigure)
    {
        CGeometryPath path;
        const D2D1_BEZIER_SEGMENT curve{ { 0.f, 10.f }, { 10.f, 10.f }, { 10.f, 0.f } };
        path.AddBeziers(&curve, 1);
        Assert::AreEqual(E_FAIL, path.Close());
        Assert::IsFalse(path.HasBezier());
        Assert::IsTrue(path.GetPointList().IsEmpty());
        Assert::IsTrue(path.GetTypeList().IsEmpty());
    }

    TEST_METHOD(TestMultipleFigures)
    {
        CGeometryPath path;

        // 第一个子图形
        path.BeginFigure({ 0.0f, 0.0f }, D2D1_FIGURE_BEGIN_FILLED);
        D2D1_POINT_2F pts1[] = { { 10.0f, 0.0f } };
        path.AddLines(pts1, 1);
        path.EndFigure(D2D1_FIGURE_END_CLOSED);

        // 第二个子图形
        path.BeginFigure({ 20.0f, 20.0f }, D2D1_FIGURE_BEGIN_HOLLOW);
        D2D1_POINT_2F pts2[] = { { 30.0f, 20.0f } };
        path.AddLines(pts2, 1);
        path.EndFigure(D2D1_FIGURE_END_OPEN);

        // 第三个子图形
        path.BeginFigure({ 40.0f, 40.0f }, D2D1_FIGURE_BEGIN_FILLED);
        D2D1_POINT_2F pts3[] = { { 50.0f, 40.0f } };
        path.AddLines(pts3, 1);
        path.EndFigure(D2D1_FIGURE_END_CLOSED);

        path.Close();

        auto& vType = path.GetTypeList();

        // 应该有3个BeginFigure和3个EndFigure
        int beginCount = 0;
        int endCount = 0;
        for (size_t i = 0; i < vType.Size(); ++i)
        {
            if (HasFlag(vType[i], PathType::FgBegin))
                beginCount++;
            if (HasFlag(vType[i], PathType::FgEnd))
                endCount++;
        }

        Assert::AreEqual(3, beginCount, L"Should have 3 figure begins");
        Assert::AreEqual(3, endCount, L"Should have 3 figure ends");
    }

    TEST_METHOD(TsFlattenBezierFlags)
    {

    }
};
TS_NS_END