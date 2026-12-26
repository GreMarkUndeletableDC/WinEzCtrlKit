#include "pch.h"
#include "../eck/CByteBuffer.h"

#include <array>
#include <vector>

using namespace eck;

TS_NS_BEGIN

static void AssertBytes(const CByteBuffer& bb, std::initializer_list<BYTE> expected)
{
    Assert::AreEqual(expected.size(), bb.Size());
    size_t i = 0;
    for (BYTE by : expected)
        Assert::AreEqual(by, bb[i++]);
}

TEST_CLASS(TsCByteBuffer)
{
public:
    //============================================================
    // 构造 / 析构 / 赋值
    //============================================================
    TEST_METHOD(TsDefaultConstructor)
    {
        CByteBuffer bb;
        Assert::AreEqual(size_t(0), bb.Size());
        Assert::AreEqual(size_t(0), bb.Capacity());
        Assert::IsTrue(bb.IsEmpty());
        Assert::IsNull(bb.Data());
        Assert::IsTrue(bb.begin() == bb.end());
        Assert::IsTrue(bb.cbegin() == bb.cend());
    }

    TEST_METHOD(TsSizeConstructor)
    {
        CByteBuffer bb(size_t(5));
        Assert::AreEqual(size_t(5), bb.Size());
        Assert::IsTrue(bb.Capacity() >= 5);
        Assert::IsNotNull(bb.Data());
        Assert::IsFalse(bb.IsEmpty());

        CByteBuffer empty(size_t(0));
        Assert::AreEqual(size_t(0), empty.Size());
        Assert::AreEqual(size_t(0), empty.Capacity());
        Assert::IsNull(empty.Data());
    }

    TEST_METHOD(TsPointerConstructor)
    {
        const BYTE src[]{ 1, 2, 3, 4 };
        CByteBuffer bb(src, 4);
        AssertBytes(bb, { 1, 2, 3, 4 });

        CByteBuffer bbEmpty(nullptr, 0);
        Assert::AreEqual(size_t(0), bbEmpty.Size());
    }

    TEST_METHOD(TsInitializerListConstructor)
    {
        CByteBuffer bb{ 1, 2, 3 };
        AssertBytes(bb, { 1, 2, 3 });
    }

    TEST_METHOD(TsCopyConstructor)
    {
        CByteBuffer a{ 1, 2, 3, 4 };
        CByteBuffer b(a);
        Assert::AreEqual(a.Size(), b.Size());
        Assert::IsTrue(a.Data() != b.Data());   // 深拷贝
        AssertBytes(b, { 1, 2, 3, 4 });
    }

    TEST_METHOD(TsMoveConstructor)
    {
        CByteBuffer a{ 1, 2, 3 };
        const BYTE* pOld = a.Data();
        CByteBuffer b(std::move(a));
        Assert::IsTrue(b.Data() == pOld);
        AssertBytes(b, { 1, 2, 3 });
        Assert::AreEqual(size_t(0), a.Size());
        Assert::AreEqual(size_t(0), a.Capacity());
        Assert::IsNull(a.Data());
    }

    TEST_METHOD(TsCopyAssignment)
    {
        CByteBuffer a{ 1, 2, 3, 4, 5 };
        CByteBuffer b{ 9 };
        b = a;
        AssertBytes(b, { 1, 2, 3, 4, 5 });
        Assert::IsTrue(a.Data() != b.Data());

        // 自赋值
        b = b;
        AssertBytes(b, { 1, 2, 3, 4, 5 });
    }

    TEST_METHOD(TsMoveAssignment)
    {
        CByteBuffer a{ 1, 2, 3 };
        CByteBuffer b;
        b = std::move(a);
        AssertBytes(b, { 1, 2, 3 });
        Assert::AreEqual(size_t(0), a.Size());
        Assert::IsNull(a.Data());

        // 目标非空：交换语义
        CByteBuffer c{ 9, 9 };
        c = std::move(b);
        AssertBytes(c, { 1, 2, 3 });

        // 自移动赋值
        c = std::move(c);
        AssertBytes(c, { 1, 2, 3 });
    }

    TEST_METHOD(TsAssignmentFromContainer)
    {
        CByteBuffer bb;
        bb = std::initializer_list<BYTE>{ 5, 6, 7 };
        AssertBytes(bb, { 5, 6, 7 });

        std::array<BYTE, 3> arr{ 8, 9, 10 };
        std::span<BYTE, 3> sp(arr);
        bb = sp;
        AssertBytes(bb, { 8, 9, 10 });
    }

    //============================================================
    // 基本访问
    //============================================================
    TEST_METHOD(TsElementAccess)
    {
        CByteBuffer bb{ 1, 2, 3 };
        Assert::AreEqual(BYTE(1), bb.Front());
        Assert::AreEqual(BYTE(3), bb.Back());
        Assert::AreEqual(BYTE(2), bb.At(1));
        Assert::AreEqual(BYTE(2), bb[1]);

        bb[1] = 42;
        Assert::AreEqual(BYTE(42), bb[1]);
        bb.Front() = 10;
        bb.Back() = 30;
        AssertBytes(bb, { 10, 42, 30 });

        const CByteBuffer& cbb = bb;
        Assert::AreEqual(BYTE(10), cbb.Front());
        Assert::AreEqual(BYTE(42), cbb[1]);
        Assert::AreEqual(BYTE(30), cbb.Back());
        Assert::AreEqual(BYTE(10), cbb.At(0));
    }

    //============================================================
    // Assign / CopyTo
    //============================================================
    TEST_METHOD(TsAssign)
    {
        CByteBuffer bb;
        const BYTE src[]{ 1, 2, 3 };
        bb.Assign(src, 3);
        AssertBytes(bb, { 1, 2, 3 });

        // 缩短
        bb.Assign(src, 1);
        AssertBytes(bb, { 1 });

        // 长度 0 且空指针
        bb.Assign(nullptr, 0);
        Assert::IsTrue(bb.IsEmpty());

        // initializer_list
        bb.Assign(std::initializer_list<BYTE>{ 4, 5 });
        AssertBytes(bb, { 4, 5 });

        // span
        std::array<BYTE, 2> arr{ 6, 7 };
        bb.Assign(std::span<BYTE>{ arr });
        AssertBytes(bb, { 6, 7 });
    }

    TEST_METHOD(TsCopyTo)
    {
        CByteBuffer bb{ 1, 2, 3, 4, 5 };
        BYTE dst[8]{};
        Assert::AreEqual(size_t(5), bb.CopyTo(dst, 8));
        Assert::AreEqual(BYTE(1), dst[0]);
        Assert::AreEqual(BYTE(5), dst[4]);

        BYTE dst2[8]{};
        Assert::AreEqual(size_t(3), bb.CopyTo(dst2, 3));   // 截断
        Assert::AreEqual(BYTE(3), dst2[2]);

        BYTE dst3[2]{ 9, 9 };
        Assert::AreEqual(size_t(0), bb.CopyTo(dst3, 0));
        Assert::AreEqual(BYTE(9), dst3[0]);
    }

    //============================================================
    // Attach / Detach
    //============================================================
    TEST_METHOD(TsAttachDetach)
    {
        CByteBuffer a{ 1, 2, 3, 4, 5 };
        a.Reserve(32);
        const size_t cbCap = a.Capacity();
        OWNED_RAW_BUFFER buf{};
        a.Detach(buf);
        Assert::IsTrue(a.IsEmpty());
        Assert::AreEqual(size_t(0), a.Capacity());
        Assert::IsNull(a.Data());
        Assert::AreEqual(size_t(5), buf.cbValid);
        Assert::AreEqual(cbCap, buf.cbCapacity);
        Assert::IsNotNull(buf.pData);

        CByteBuffer b;
        b.Attach(buf);
        AssertBytes(b, { 1, 2, 3, 4, 5 });
        Assert::AreEqual(cbCap, b.Capacity());

        // Attach 空缓冲
        CByteBuffer c{ 7, 8 };
        OWNED_RAW_BUFFER empty{};
        c.Attach(empty);
        Assert::IsTrue(c.IsEmpty());
        Assert::IsNull(c.Data());
        Assert::AreEqual(size_t(0), c.Capacity());

        // 空缓冲 Detach/Attach
        CByteBuffer d;
        OWNED_RAW_BUFFER bufD{};
        d.Detach(bufD);
        Assert::IsNull(bufD.pData);
        Assert::AreEqual(size_t(0), bufD.cbValid);
        Assert::AreEqual(size_t(0), bufD.cbCapacity);
        d.Attach(bufD);
        Assert::IsTrue(d.IsEmpty());
    }

    //============================================================
    // Reserve / ReSize / ShrinkToFit / ExtendToCapacity / Clear / Zero
    //============================================================
    TEST_METHOD(TsReserveAndReSize)
    {
        CByteBuffer bb;
        bb.Reserve(10);
        Assert::IsTrue(bb.Capacity() >= 10);
        Assert::IsTrue(bb.IsEmpty());

        bb.Reserve(5);   // 不缩小
        Assert::IsTrue(bb.Capacity() >= 10);

        bb.PushBack(std::initializer_list<BYTE>{ 1, 2, 3 });
        const size_t cap = bb.Capacity();
        bb.Reserve(100);
        Assert::IsTrue(bb.Capacity() >= 100);
        Assert::IsTrue(bb.Capacity() > cap);
        AssertBytes(bb, { 1, 2, 3 });   // 扩容后内容保留

        bb.ReSize(2);
        AssertBytes(bb, { 1, 2 });
        bb.ReSize(4);    // 增长不初始化，仅检查尺寸
        Assert::AreEqual(size_t(4), bb.Size());
        Assert::AreEqual(BYTE(1), bb[0]);
        Assert::AreEqual(BYTE(2), bb[1]);
    }

    TEST_METHOD(TsShrinkToFit)
    {
        CByteBuffer bb{ 1, 2, 3, 4, 5 };
        bb.Reserve(64);
        bb.Erase(1, 3);
        AssertBytes(bb, { 1, 5 });
        bb.ShrinkToFit();
        Assert::AreEqual(bb.Size(), bb.Capacity());
        AssertBytes(bb, { 1, 5 });

        // 收缩到 0
        bb.Assign(nullptr, 0);
        bb.ShrinkToFit();
        Assert::IsTrue(bb.IsEmpty());
        Assert::AreEqual(size_t(0), bb.Capacity());
    }

    TEST_METHOD(TsExtendToCapacity)
    {
        CByteBuffer bb{ 1, 2, 3 };
        bb.Reserve(20);
        const size_t cap = bb.Capacity();
        bb.ExtendToCapacity();
        Assert::AreEqual(cap, bb.Size());
        Assert::AreEqual(cap, bb.Capacity());
        Assert::AreEqual(BYTE(1), bb[0]);

        CByteBuffer empty;
        empty.ExtendToCapacity();
        Assert::IsTrue(empty.IsEmpty());
    }

    TEST_METHOD(TsClearAndZero)
    {
        CByteBuffer bb{ 1, 2, 3, 4 };
        const size_t cap = bb.Capacity();
        bb.Clear();
        Assert::IsTrue(bb.IsEmpty());
        Assert::AreEqual(cap, bb.Capacity());

        bb.Assign(std::initializer_list<BYTE>{ 5, 6, 7 });
        bb.Zero();
        AssertBytes(bb, { 0, 0, 0 });
    }

    //============================================================
    // PushBack / PopBack / +=
    //============================================================
    TEST_METHOD(TsPushBackVariants)
    {
        CByteBuffer bb;
        const BYTE p[]{ 1, 2 };
        bb.PushBack(p, 2);
        AssertBytes(bb, { 1, 2 });

        bb.PushBack(std::initializer_list<BYTE>{ 3, 4 });
        AssertBytes(bb, { 1, 2, 3, 4 });

        CByteBuffer other{ 5, 6 };
        bb.PushBack(other);
        AssertBytes(bb, { 1, 2, 3, 4, 5, 6 });

        bb.PushBackByte(BYTE(7));
        AssertBytes(bb, { 1, 2, 3, 4, 5, 6, 7 });

        BYTE* pWrite = bb.PushBack(size_t(2));
        pWrite[0] = 8;
        pWrite[1] = 9;
        AssertBytes(bb, { 1, 2, 3, 4, 5, 6, 7, 8, 9 });

        BYTE* pNoExtra = bb.PushBackNoExtra(1);
        pNoExtra[0] = 10;
        AssertBytes(bb, { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 });

        // vector 与 span
        std::vector<int> vi{ 0x01020304 };
        bb.PushBack(vi);
        Assert::AreEqual(size_t(10 + sizeof(int)), bb.Size());
        Assert::IsTrue(memcmp(bb.Data() + 10, vi.data(), sizeof(int)) == 0);

        std::array<BYTE, 2> arr{ 11, 12 };
        bb.PushBack(std::span<BYTE>{ arr });
        Assert::AreEqual(BYTE(11), bb[bb.Size() - 2]);
        Assert::AreEqual(BYTE(12), bb[bb.Size() - 1]);
    }

    TEST_METHOD(TsPushBackTemplate)
    {
        CByteBuffer bb;
        int* p = bb.PushBack<int>();
        *p = 0x12345678;
        Assert::AreEqual(size_t(sizeof(int)), bb.Size());
        int v{};
        memcpy(&v, bb.Data(), sizeof(int));
        Assert::AreEqual(0x12345678, v);
    }

    TEST_METHOD(TsOperatorAddAssign)
    {
        CByteBuffer bb;
        CByteBuffer a{ 1, 2 };
        bb += a;
        AssertBytes(bb, { 1, 2 });

        std::vector<BYTE> v{ 3, 4 };
        bb += v;
        AssertBytes(bb, { 1, 2, 3, 4 });

        std::array<BYTE, 2> arr{ 5, 6 };
        bb += std::span<BYTE>{ arr };
        AssertBytes(bb, { 1, 2, 3, 4, 5, 6 });
    }

    TEST_METHOD(TsPopBack)
    {
        CByteBuffer bb{ 1, 2, 3, 4, 5 };
        bb.PopBack();
        AssertBytes(bb, { 1, 2, 3, 4 });
        bb.PopBack(3);
        AssertBytes(bb, { 1 });
        bb.PopBack(0);
        AssertBytes(bb, { 1 });
    }

    //============================================================
    // Insert / Erase
    //============================================================
    TEST_METHOD(TsInsert)
    {
        CByteBuffer bb{ 1, 2, 3 };
        const BYTE p[]{ 8, 9 };
        bb.Insert(1, p, 2);
        AssertBytes(bb, { 1, 8, 9, 2, 3 });

        bb.Insert(0, std::initializer_list<BYTE>{ 7 });
        AssertBytes(bb, { 7, 1, 8, 9, 2, 3 });

        bb.Insert(bb.Size(), BYTE(6));   // 尾部插入单字节
        AssertBytes(bb, { 7, 1, 8, 9, 2, 3, 6 });

        CByteBuffer ins{ 0 };
        bb.Insert(2, ins);
        AssertBytes(bb, { 7, 1, 0, 8, 9, 2, 3, 6 });

        std::vector<BYTE> v{ 4, 5 };
        bb.Insert(1, v);
        AssertBytes(bb, { 7, 4, 5, 1, 0, 8, 9, 2, 3, 6 });

        std::array<BYTE, 2> arr{ 2, 2 };
        bb.Insert(0, std::span<BYTE>{ arr });
        Assert::AreEqual(BYTE(2), bb[0]);
        Assert::AreEqual(BYTE(2), bb[1]);
        Assert::AreEqual(size_t(12), bb.Size());

        // 插入空内容不改变
        const size_t sizeBefore = bb.Size();
        bb.Insert(1, nullptr, 0);
        Assert::AreEqual(sizeBefore, bb.Size());
        bb.Insert(1, std::initializer_list<BYTE>{});
        Assert::AreEqual(sizeBefore, bb.Size());
    }

    TEST_METHOD(TsErase)
    {
        CByteBuffer bb{ 1, 2, 3, 4, 5 };
        bb.Erase(1, 2);
        AssertBytes(bb, { 1, 4, 5 });
        bb.Erase(0, 1);
        AssertBytes(bb, { 4, 5 });
        bb.Erase(1, 0);     // 长度 0 不改变
        AssertBytes(bb, { 4, 5 });
        bb.Erase(0, 2);
        Assert::IsTrue(bb.IsEmpty());
    }

    //============================================================
    // Replace / ReplaceSub
    //============================================================
    TEST_METHOD(TsReplace)
    {
        CByteBuffer bb{ 1, 2, 3, 4 };
        const BYTE a[]{ 9, 8 };
        bb.Replace(1, 2, a, 2);         // 等长
        AssertBytes(bb, { 1, 9, 8, 4 });

        bb.Replace(1, 2, a, 1);         // 缩短
        AssertBytes(bb, { 1, 9, 4 });

        const BYTE b[]{ 5, 6, 7 };
        bb.Replace(1, 1, b, 3);         // 增长
        AssertBytes(bb, { 1, 5, 6, 7, 4 });

        bb.Replace(0, 1, std::initializer_list<BYTE>{ 0 });
        AssertBytes(bb, { 0, 5, 6, 7, 4 });

        CByteBuffer rb{ 1, 1 };
        bb.Replace(2, 2, rb);
        AssertBytes(bb, { 0, 5, 1, 1, 4 });

        // 删除
        bb.Replace(1, 3, nullptr, 0);
        AssertBytes(bb, { 0, 4 });
    }

    TEST_METHOD(TsReplaceSub)
    {
        CByteBuffer bb{ 1, 2, 3, 2, 3 };
        const BYTE pat[]{ 2, 3 };
        const BYTE rep[]{ 9 };
        bb.ReplaceSub(pat, 2, rep, 1);  // 全部替换，缩短
        AssertBytes(bb, { 1, 9, 9 });

        // 限制次数
        CByteBuffer bb2{ 1, 2, 3, 2, 3 };
        bb2.ReplaceSub(pat, 2, rep, 1, 0, 1);
        AssertBytes(bb2, { 1, 9, 2, 3 });

        // growing replacement
        CByteBuffer bb3{ 1, 2, 3, 2, 3, 2, 3 };
        const BYTE rep3[]{ 7, 7, 7 };
        bb3.ReplaceSub(pat, 2, rep3, 3);
        AssertBytes(bb3, { 1, 7, 7, 7, 7, 7, 7, 7, 7, 7 });

        // posStart 起始位置
        CByteBuffer bb4{ 1, 2, 1, 2, 1 };
        const BYTE one[]{ 1 };
        const BYTE nine[]{ 9 };
        bb4.ReplaceSub(one, 1, nine, 1, 2);
        AssertBytes(bb4, { 1, 2, 9, 2, 9 });

        // CByteBuffer 参数版本
        CByteBuffer bb5{ 5, 6, 5, 6 };
        CByteBuffer bPat{ 5, 6 }, bRep{ 1, 2, 3, 4 };
        bb5.ReplaceSub(bPat, bRep);
        AssertBytes(bb5, { 1, 2, 3, 4, 1, 2, 3, 4 });

        // 空模式不改变
        CByteBuffer bb6{ 1, 2 };
        bb6.ReplaceSub(nullptr, 0, rep, 1);
        AssertBytes(bb6, { 1, 2 });
    }

    //============================================================
    // MakeSpace / MakeRepeatSequence
    //============================================================
    TEST_METHOD(TsMakeSpace)
    {
        CByteBuffer bb{ 1, 2, 3, 4 };
        bb.MakeSpace(2, 1);     // 截到 1+2 并清零 [1,3)
        AssertBytes(bb, { 1, 0, 0 });

        CByteBuffer empty;
        empty.MakeSpace(3);
        AssertBytes(empty, { 0, 0, 0 });
    }

    TEST_METHOD(TsMakeRepeatSequence)
    {
        CByteBuffer bb;
        const BYTE pat[]{ 1, 2 };
        bb.MakeRepeatSequence(3, pat, 2);
        AssertBytes(bb, { 1, 2, 1, 2, 1, 2 });

        CByteBuffer bb2;
        bb2.MakeRepeatSequence(0, pat, 2);
        Assert::IsTrue(bb2.IsEmpty());
    }

    //============================================================
    // Find / RFind / FindByte
    //============================================================
    TEST_METHOD(TsFind)
    {
        CByteBuffer bb{ 1, 2, 3, 4, 2, 3 };
        const BYTE sub[]{ 2, 3 };
        Assert::AreEqual(size_t(1), bb.Find(sub, 2));
        Assert::AreEqual(size_t(4), bb.Find(sub, 2, 2));
        Assert::AreEqual(SIZE_MAX, bb.Find(sub, 2, 5));
        Assert::AreEqual(size_t(1), bb.Find(sub, 2, 1));

        const BYTE missing[]{ 9, 9 };
        Assert::AreEqual(SIZE_MAX, bb.Find(missing, 2));
        Assert::AreEqual(SIZE_MAX, bb.Find(sub, 3));   // 子串超出
    }

    TEST_METHOD(TsRFind)
    {
        CByteBuffer bb{ 1, 2, 3, 4, 2, 3 };
        const BYTE sub[]{ 2, 3 };
        Assert::AreEqual(size_t(4), bb.RFind(sub, 2));
        Assert::AreEqual(size_t(1), bb.RFind(sub, 2, 3));
        Assert::AreEqual(size_t(1), bb.RFind(sub, 2, 1));
        Assert::AreEqual(SIZE_MAX, bb.RFind(sub, 2, 0));

        const BYTE missing[]{ 9, 9 };
        Assert::AreEqual(SIZE_MAX, bb.RFind(missing, 2));
        Assert::AreEqual(SIZE_MAX, bb.RFind(sub, 3));
    }

    TEST_METHOD(TsFindMemoryFreeFunctions)
    {
        CByteBuffer main{ 1, 2, 3, 2, 3 };
        CByteBuffer sub{ 2, 3 };
        Assert::AreEqual(size_t(1), FindMemory(main, sub));
        Assert::AreEqual(size_t(3), FindMemory(main, sub, 2));
        Assert::AreEqual(size_t(3), RFindMemory(main, sub));        // 默认从末尾开始
        Assert::AreEqual(size_t(3), RFindMemory(main, sub, 3));
        Assert::AreEqual(size_t(1), RFindMemory(main, sub, 2));

        CByteBuffer empty;
        Assert::AreEqual(size_t(0), FindMemory(main, empty));
        Assert::AreEqual(main.Size(), RFindMemory(main, empty));
        Assert::AreEqual(SIZE_MAX, FindMemory(main, sub, 100));
    }

    TEST_METHOD(TsFindOverlappingPrefixRegression)
    {
        // 曾经的 bug：搜索 "ab" 于 "aab" 时跳过第二位导致找不到
        CByteBuffer bb{ 'a', 'a', 'b' };
        const BYTE pat[]{ 'a', 'b' };
        Assert::AreEqual(size_t(1), bb.Find(pat, 2));
        Assert::AreEqual(size_t(1), bb.RFind(pat, 2));
        Assert::AreEqual(size_t(1), FindMemory(bb.Data(), bb.Size(), pat, 2));

        const BYTE rep[]{ 'X' };
        bb.ReplaceSub(pat, 2, rep, 1);
        AssertBytes(bb, { 'a', 'X' });
    }

    TEST_METHOD(TsFindByte)
    {
        CByteBuffer bb{ 1, 2, 3, 2 };
        Assert::AreEqual(size_t(1), bb.FindByte(2));
        Assert::AreEqual(size_t(3), bb.FindByte(2, 2));
        Assert::AreEqual(SIZE_MAX, bb.FindByte(9));
        Assert::AreEqual(SIZE_MAX, bb.FindByte(1, 1));
        Assert::AreEqual(SIZE_MAX, bb.FindByte(1, 100));   // 越界保护
        Assert::AreEqual(SIZE_MAX, bb.FindByte(1, bb.Size()));
    }

    //============================================================
    // Span / SubByteBuffer / 迭代器
    //============================================================
    TEST_METHOD(TsSpanAndSubBuffer)
    {
        CByteBuffer bb{ 1, 2, 3, 4 };
        auto sp = bb.ToSpan();
        Assert::AreEqual(size_t(4), sp.size());
        Assert::AreEqual(BYTE(1), sp[0]);
        sp[1] = 20;
        Assert::AreEqual(BYTE(20), bb[1]);

        const CByteBuffer& cbb = bb;
        auto csp = cbb.ToSpan();
        Assert::AreEqual(size_t(4), csp.size());
        Assert::AreEqual(BYTE(20), csp[1]);

        auto sub = bb.SubSpan(1, 2);
        Assert::AreEqual(size_t(2), sub.size());
        Assert::AreEqual(BYTE(20), sub[0]);
        Assert::AreEqual(BYTE(3), sub[1]);
        sub[0] = 30;
        Assert::AreEqual(BYTE(30), bb[1]);

        auto csub = cbb.SubSpan(2, 2);
        Assert::AreEqual(BYTE(3), csub[0]);
        Assert::AreEqual(BYTE(4), csub[1]);

        CByteBuffer copy = bb.SubByteBuffer(1, 2);
        AssertBytes(copy, { 30, 3 });
        Assert::IsTrue(copy.Data() != bb.Data());
    }

    TEST_METHOD(TsIterators)
    {
        CByteBuffer bb{ 1, 2, 3 };
        BYTE sum = 0;
        for (BYTE by : bb)
            sum += by;
        Assert::AreEqual(BYTE(6), sum);

        const CByteBuffer& cbb = bb;
        size_t count = 0;
        for (auto it = cbb.begin(); it != cbb.end(); ++it)
            ++count;
        Assert::AreEqual(size_t(3), count);
        Assert::AreEqual(size_t(3), size_t(cbb.end() - cbb.cbegin()));

        // 反向迭代
        auto rit = bb.rbegin();
        Assert::AreEqual(BYTE(3), *rit);
        ++rit;
        Assert::AreEqual(BYTE(2), *rit);

        const CByteBuffer& crb = bb;
        Assert::AreEqual(BYTE(3), *crb.crbegin());
    }

    //============================================================
    // operator+ / operator== / hash
    //============================================================
    TEST_METHOD(TsOperatorPlusAndEq)
    {
        CByteBuffer a{ 1, 2 };
        CByteBuffer b{ 3, 4 };
        CByteBuffer sum = a + b;
        AssertBytes(sum, { 1, 2, 3, 4 });

        Assert::IsTrue(a == CByteBuffer{ 1, 2 });
        Assert::IsFalse(a == b);
        Assert::IsTrue(a == std::initializer_list<BYTE>{ 1, 2 });
        Assert::IsFalse(a == std::initializer_list<BYTE>{ 1, 2, 3 });

        CByteBuffer empty1, empty2;
        Assert::IsTrue(empty1 == empty2);
        Assert::IsTrue(empty1 == std::initializer_list<BYTE>{});
    }

    TEST_METHOD(TsHash)
    {
        CByteBuffer a{ 1, 2, 3 };
        CByteBuffer b{ 1, 2, 3 };
        CByteBuffer c{ 1, 2, 4 };
        std::hash<CByteBuffer> h;
        Assert::AreEqual(h(a), h(b));
        Assert::IsTrue(h(a) != h(c));
    }
};

TS_NS_END
