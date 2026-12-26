#include "pch.h"
#include "../eck/CString.h"

#include <string>
#include <string_view>

using namespace eck;

TS_NS_BEGIN

static void AssertW(const CStringW& s, const wchar_t* expected)
{
    Assert::AreEqual((int)wcslen(expected), s.Size());
    Assert::AreEqual(0, wcscmp(s.Data(), expected));
}

static void AssertA(const CStringA& s, const char* expected)
{
    Assert::AreEqual((int)strlen(expected), s.Size());
    Assert::AreEqual(0, strcmp(s.Data(), expected));
}

static void AssertViewW(std::wstring_view sv, const wchar_t* expected)
{
    Assert::AreEqual(wcslen(expected), sv.size());
    Assert::AreEqual(0, wcsncmp(sv.data(), expected, sv.size()));
}

TEST_CLASS(TsCRefStr)
{
public:
    TEST_METHOD(TsToBstr)
    {
        CStringT<WCHAR> strW(L"Hello, 世界");
        BSTR bstr = strW.ToBSTR();
        Assert::AreEqual((UINT)SysStringLen(bstr), (UINT)strW.Size());
        Assert::AreEqual(0, wcscmp(bstr, L"Hello, 世界"));
        SysFreeString(bstr);
        CStringT<CHAR> strA("Hello, World");
        bstr = strA.ToBSTR();
        Assert::AreEqual((UINT)SysStringLen(bstr), (UINT)strA.Size());
        Assert::AreEqual(0, wcscmp(bstr, L"Hello, World"));
        SysFreeString(bstr);

        CStringA strEmpty{};
        bstr = strEmpty.ToBSTR();
        Assert::AreEqual(0u, SysStringLen(bstr));
        SysFreeString(bstr);
    }

    TEST_METHOD(TsAssignBstr)
    {
        CStringW sw;
        BSTR b = SysAllocString(L"Hello 世界");
        Assert::AreEqual(8, sw.AssignBSTR(b));
        AssertW(sw, L"Hello 世界");

        CStringA sa;
        Assert::IsTrue(sa.AssignBSTR(b) > 0);
        Assert::AreEqual(0, strncmp(sa.Data(), "Hello ", 6));
        SysFreeString(b);

        // 单个 ASCII 字符
        b = SysAllocString(L"A");
        CStringA sa1;
        Assert::AreEqual(1, sa1.AssignBSTR(b));
        AssertA(sa1, "A");
        CStringW sw1;
        Assert::AreEqual(1, sw1.AssignBSTR(b));
        AssertW(sw1, L"A");
        SysFreeString(b);

        // 空 BSTR
        b = SysAllocString(L"");
        CStringW swE(L"old");
        Assert::AreEqual(0, swE.AssignBSTR(b));
        Assert::IsTrue(swE.IsEmpty());
        CStringA saE("old");
        Assert::AreEqual(0, saE.AssignBSTR(b));
        Assert::IsTrue(saE.IsEmpty());
        SysFreeString(b);

        // 空指针
        CStringW swN(L"old");
        Assert::AreEqual(0, swN.AssignBSTR(nullptr));
        Assert::IsTrue(swN.IsEmpty());
    }

    TEST_METHOD(TsAssignStrret)
    {
        // STRRET_WSTR
        BSTR b = SysAllocString(L"Hi");
        STRRET sr{};
        sr.uType = STRRET_WSTR;
        sr.pOleStr = b;
        CStringW sw;
        Assert::AreEqual(2, sw.AssignSTRRET(sr));
        AssertW(sw, L"Hi");
        CStringA sa;
        Assert::AreEqual(2, sa.AssignSTRRET(sr));
        AssertA(sa, "Hi");
        SysFreeString(b);

        // STRRET_CSTR
        STRRET srC{};
        srC.uType = STRRET_CSTR;
        memcpy(srC.cStr, "abc", 4);
        CStringA saC;
        Assert::AreEqual(3, saC.AssignSTRRET(srC));
        AssertA(saC, "abc");
        CStringW swC;
        Assert::AreEqual(3, swC.AssignSTRRET(srC));
        AssertW(swC, L"abc");

        // STRRET_OFFSET (ANSI)
        CHAR bufA[16]{};
        memcpy(bufA + 4, "xyz", 4);
        STRRET srA{};
        srA.uType = STRRET_OFFSET;
        srA.uOffset = 4;
        CStringA saO;
        Assert::AreEqual(3, saO.AssignSTRRET(srA, (PITEMIDLIST)bufA));
        AssertA(saO, "xyz");

        // STRRET_OFFSET (WCHAR)
        WCHAR bufW[16]{ 0, 0, L'p', L'q', L'r', 0 };
        STRRET srW{};
        srW.uType = STRRET_OFFSET;
        srW.uOffset = 4;
        CStringW swO;
        Assert::AreEqual(3, swO.AssignSTRRET(srW, (PITEMIDLIST)bufW));
        AssertW(swO, L"pqr");
    }
};

TEST_CLASS(TsCString)
{
public:
    //============================================================
    // 基础属性
    //============================================================
    TEST_METHOD(TsDefaultAndSizes)
    {
        CStringW w;
        Assert::AreEqual(0, w.Size());
        Assert::IsTrue(w.IsEmpty());
        Assert::AreEqual(CStringW::LocalBufferSize, w.Capacity());
        Assert::IsTrue(w.IsLocal());
        Assert::IsNotNull(w.Data());
        Assert::IsTrue(w.Data()[0] == L'\0');
        Assert::AreEqual((size_t)sizeof(WCHAR), w.ByteSize());
        Assert::AreEqual((size_t)0, w.ByteSizePure());
        Assert::AreEqual((size_t)(CStringW::LocalBufferSize * sizeof(WCHAR)), w.ByteCapacity());

        CStringA a;
        Assert::AreEqual(0, a.Size());
        Assert::IsTrue(a.IsLocal());
        Assert::IsNotNull(a.Data());
        Assert::IsTrue(a.Data()[0] == '\0');
        Assert::AreEqual((size_t)1, a.ByteSize());

        CStringW w2(L"abc");
        Assert::AreEqual(3, w2.Size());
        Assert::AreEqual((size_t)8, w2.ByteSize());
        Assert::AreEqual((size_t)6, w2.ByteSizePure());
        Assert::IsFalse(w2.IsEmpty());
    }

    //============================================================
    // 构造
    //============================================================
    TEST_METHOD(TsConstructors)
    {
        CStringW w1(L"abc");
        AssertW(w1, L"abc");

        CStringW w2(L"abcdef", 3);
        AssertW(w2, L"abc");

        CStringW wNull((PCWSTR)nullptr);
        Assert::IsTrue(wNull.IsEmpty());
        Assert::IsTrue(wNull.IsLocal());

        CStringA a1("abc");
        AssertA(a1, "abc");
        CStringA a2("abcdef", 2);
        AssertA(a2, "ab");

        CStringW wSize(5);
        Assert::AreEqual(5, wSize.Size());
        Assert::IsTrue(wSize.Capacity() >= 6);
        Assert::IsTrue(wSize.Data()[5] == L'\0');
        CStringW wZero(0);
        Assert::AreEqual(0, wZero.Size());

        std::wstring ws(L"hello");
        CStringW w3(ws);
        AssertW(w3, L"hello");
        CStringW w4(std::wstring_view(L"view"));
        AssertW(w4, L"view");
        std::string as("narrow");
        CStringA a3(as);
        AssertA(a3, "narrow");
        CStringA a4(std::string_view("sv"));
        AssertA(a4, "sv");

        // 从 UNICODE_STRING / ANSI_STRING（Length 以字节计）
        UNICODE_STRING us{};
        us.Buffer = w1.Data();
        us.Length = (USHORT)(3 * sizeof(WCHAR));
        us.MaximumLength = (USHORT)w1.ByteCapacity();
        CStringW wFromNt(us);
        AssertW(wFromNt, L"abc");

        UNICODE_STRING usEmpty{};
        CStringW wFromNtEmpty(usEmpty);
        Assert::IsTrue(wFromNtEmpty.IsEmpty());

        ANSI_STRING ans{};
        ans.Buffer = a1.Data();
        ans.Length = 3;
        ans.MaximumLength = (USHORT)a1.ByteCapacity();
        CStringA aFromNt(ans);
        AssertA(aFromNt, "abc");
    }

    TEST_METHOD(TsCopyMove)
    {
        CStringW s(L"abc");
        CStringW c(s);
        AssertW(c, L"abc");
        Assert::IsTrue(c.Data() != s.Data());
        Assert::IsTrue(c.IsLocal());

        CStringW big;
        big.Assign(std::wstring(64, L'x'));
        Assert::IsFalse(big.IsLocal());
        CStringW bigCopy(big);
        Assert::AreEqual(64, bigCopy.Size());
        Assert::IsFalse(bigCopy.IsLocal());
        Assert::IsTrue(bigCopy.Data() != big.Data());
        Assert::IsTrue(wmemcmp(bigCopy.Data(), big.Data(), 64) == 0);

        const WCHAR* pOld = bigCopy.Data();
        CStringW mov(std::move(bigCopy));
        Assert::AreEqual(64, mov.Size());
        Assert::IsTrue(mov.Data() == pOld);
        Assert::IsTrue(bigCopy.IsEmpty());
        Assert::IsTrue(bigCopy.IsLocal());

        CStringW x(L"ab"), y(L"cdef");
        y = x;
        AssertW(y, L"ab");
        y = y;
        AssertW(y, L"ab");

        CStringW z;
        z = std::move(y);
        AssertW(z, L"ab");
        Assert::IsTrue(y.IsEmpty());
        z = std::move(z);
        AssertW(z, L"ab");
    }

    //============================================================
    // 赋值
    //============================================================
    TEST_METHOD(TsAssign)
    {
        CStringW s;
        Assert::AreEqual(3, s.Assign(L"abc"));
        AssertW(s, L"abc");

        Assert::AreEqual(2, s.Assign(L"abcdef", 2));
        AssertW(s, L"ab");

        Assert::AreEqual(2, s.Assign(L"xy", -1));
        AssertW(s, L"xy");

        Assert::AreEqual(0, s.Assign(nullptr, 0));
        Assert::IsTrue(s.IsEmpty());

        s.Assign(std::wstring(L"std"));
        AssertW(s, L"std");
        s.Assign(std::wstring_view(L"sv"));
        AssertW(s, L"sv");

        WCHAR szNt[]{ L"ntstr" };
        UNICODE_STRING us{};
        us.Buffer = szNt;
        us.Length = (USHORT)(5 * sizeof(WCHAR));
        us.MaximumLength = (USHORT)sizeof(szNt);
        Assert::AreEqual(5, s.Assign(us));
        AssertW(s, L"ntstr");

        s = L"ptr";
        AssertW(s, L"ptr");
        s = (PCWSTR)nullptr;
        Assert::IsTrue(s.IsEmpty());

        CStringW& ref = (s = us);
        Assert::IsTrue(&ref == &s);
        AssertW(s, L"ntstr");

        s = std::wstring(L"std2");
        AssertW(s, L"std2");
        s = std::wstring_view(L"sv2");
        AssertW(s, L"sv2");

        CStringW other(L"other"), target;
        target = other;
        AssertW(target, L"other");
    }

    TEST_METHOD(TsReCalculateLengthAndCopyTo)
    {
        CStringW s(L"abcdef");
        s.Data()[3] = L'\0';
        Assert::AreEqual(3, s.ReCalculateLength());
        Assert::AreEqual(3, s.Size());

        CStringW s2(L"abcdef");
        s2.Data()[2] = L'\0';
        Assert::AreEqual(2, s2.ReCalculateLength(1));

        CStringW src(L"abcdef");
        WCHAR buf[8]{};
        Assert::AreEqual(6, src.CopyTo(buf, 8));
        Assert::AreEqual(0, wcscmp(buf, L"abcdef"));

        WCHAR buf2[8]{};
        Assert::AreEqual(3, src.CopyTo(buf2, 4));
        Assert::AreEqual(0, wcsncmp(buf2, L"abc", 3));
        Assert::IsTrue(buf2[3] == L'\0');

        WCHAR buf3[4]{ L'x', L'x', L'x', L'x' };
        Assert::AreEqual(0, src.CopyTo(buf3, 0));
        Assert::IsTrue(buf3[0] == L'x');
    }

    //============================================================
    // Reserve / ReSize / ShrinkToFit / ExtendToCapacity / Clear
    //============================================================
    TEST_METHOD(TsReserveReSize)
    {
        CStringW s(L"abc");
        const int cap0 = s.Capacity();
        s.Reserve(20);
        Assert::IsTrue(s.Capacity() >= 21);
        Assert::IsTrue(s.Capacity() > cap0);
        Assert::AreEqual(3, s.Size());
        AssertW(s, L"abc");
        Assert::IsFalse(s.IsLocal());

        const int cap1 = s.Capacity();
        s.Reserve(5);
        Assert::AreEqual(cap1, s.Capacity());

        s.ReSize(10);
        Assert::AreEqual(10, s.Size());
        Assert::IsTrue(s.Capacity() >= 11);
        Assert::IsTrue(s.Data()[10] == L'\0');
        Assert::IsTrue(wmemcmp(s.Data(), L"abc", 3) == 0);

        s.ReSize(2);
        Assert::AreEqual(2, s.Size());
        Assert::IsTrue(s.Data()[2] == L'\0');

        CStringW g(L"abc");
        g.ReSizeExtra(100);
        Assert::AreEqual(100, g.Size());
        Assert::IsTrue(g.Capacity() >= 101);
        Assert::IsTrue(g.Data()[100] == L'\0');
    }

    TEST_METHOD(TsExtendToCapacity)
    {
        CStringW local(L"abc");
        const int cap = local.Capacity();
        local.ExtendToCapacity();
        Assert::AreEqual(cap - 1, local.Size());
        Assert::IsTrue(local.Data()[local.Size()] == L'\0');

        CStringW heap(L"abcdefghij");
        Assert::IsFalse(heap.IsLocal());
        const int cap2 = heap.Capacity();
        heap.ExtendToCapacity();
        Assert::AreEqual(cap2 - 1, heap.Size());
        Assert::IsTrue(heap.Data()[heap.Size()] == L'\0');
    }

    TEST_METHOD(TsShrinkToFit)
    {
        CStringW local(L"abc");
        local.ShrinkToFit();
        Assert::IsTrue(local.IsLocal());
        Assert::AreEqual(CStringW::LocalBufferSize, local.Capacity());
        AssertW(local, L"abc");

        CStringW s;
        s.Assign(std::wstring(100, L'x'));
        Assert::IsFalse(s.IsLocal());
        s.PopBack(50);
        Assert::AreEqual(50, s.Size());
        s.ShrinkToFit();
        Assert::AreEqual(50, s.Size());
        Assert::AreEqual(51, s.Capacity());
        Assert::IsFalse(s.IsLocal());
        Assert::IsTrue(s.Data()[50] == L'\0');

        s.PopBack(45);
        Assert::AreEqual(5, s.Size());
        s.ShrinkToFit();
        Assert::IsTrue(s.IsLocal());
        Assert::AreEqual(CStringW::LocalBufferSize, s.Capacity());
        Assert::AreEqual(5, s.Size());
        Assert::IsTrue(wmemcmp(s.Data(), L"xxxxx", 5) == 0);
        Assert::IsTrue(s.Data()[5] == L'\0');
    }

    TEST_METHOD(TsClear)
    {
        CStringW s;
        s.Assign(std::wstring(40, L'a'));
        const int cap = s.Capacity();
        s.Clear();
        Assert::IsTrue(s.IsEmpty());
        Assert::AreEqual(0, s.Size());
        Assert::AreEqual(cap, s.Capacity());
        Assert::IsTrue(s.Data()[0] == L'\0');
    }

    //============================================================
    // PushBack / PopBack / +=
    //============================================================
    TEST_METHOD(TsPushBack)
    {
        CStringW s;
        s.PushBack(L"ab");
        AssertW(s, L"ab");
        s.PushBack(L"xxxx", 2);
        AssertW(s, L"abxx");

        CStringW part(L"yy");
        s.PushBack(part);
        AssertW(s, L"abxxyy");

        s.PushBack(std::wstring(L"zz"));
        AssertW(s, L"abxxyyzz");

        s.PushBack(std::wstring_view(L"vv"));
        AssertW(s, L"abxxyyzzvv");

        s.PushBackChar(L'!');
        AssertW(s, L"abxxyyzzvv!");

        s += L"1";
        s += part;
        s += std::wstring(L"2");
        s += std::wstring_view(L"3");
        s += L'4';
        AssertW(s, L"abxxyyzzvv!1yy234");

        WCHAR* p = s.PushBack(2);
        p[0] = L'a';
        p[1] = L'b';
        Assert::AreEqual(0, wcsncmp(s.Data() + s.Size() - 2, L"ab", 2));

        WCHAR* p2 = s.PushBackNoExtra(2);
        p2[0] = L'c';
        p2[1] = L'd';
        Assert::AreEqual(0, wcsncmp(s.Data() + s.Size() - 2, L"cd", 2));

        CStringW grow;
        for (int i = 0; i < 40; ++i)
            grow.PushBackChar((WCHAR)(L'a' + (i % 26)));
        Assert::AreEqual(40, grow.Size());
        Assert::IsFalse(grow.IsLocal());

        CStringW n(L"keep");
        n.PushBack((PCWSTR)nullptr);
        AssertW(n, L"keep");
        n.PushBack((PCWSTR)nullptr, 0);
        AssertW(n, L"keep");
    }

    TEST_METHOD(TsPopBack)
    {
        CStringW s(L"abcd");
        s.PopBack();
        AssertW(s, L"abc");
        s.PopBack(2);
        AssertW(s, L"a");
        s.PopBack(0);
        AssertW(s, L"a");
    }

    //============================================================
    // Replace / ReplaceSubString
    //============================================================
    TEST_METHOD(TsReplace)
    {
        CStringW s(L"abcdef");
        s.Replace(1, 2, L"XY", 2);
        AssertW(s, L"aXYdef");
        s.Replace(1, 2, L"Z", 1);
        AssertW(s, L"aZdef");
        s.Replace(1, 1, L"12345", 5);
        AssertW(s, L"a12345def");
        s.Replace(7, 2, L"", 0);
        AssertW(s, L"a12345d");
        s.Replace(0, 0, L"pre", 3);
        AssertW(s, L"prea12345d");
        s.Replace(s.Size(), 0, L"end", 3);
        AssertW(s, L"prea12345dend");

        s.Replace(0, 3, std::wstring_view(L"PRE"));
        AssertW(s, L"PREa12345dend");
    }

    TEST_METHOD(TsReplaceSubString)
    {
        CStringW s(L"a,b,c");
        s.ReplaceSubString(L",", 1, L";", 1);
        AssertW(s, L"a;b;c");

        CStringW s2(L"a,b,c");
        s2.ReplaceSubString(L",", -1, L";", -1, 0, 1);
        AssertW(s2, L"a;b,c");

        CStringW s3(L"a,a,a");
        s3.ReplaceSubString(L"a", 1, L"X", 1, 2);
        AssertW(s3, L"a,X,X");

        CStringW s4(L"abcabc");
        s4.ReplaceSubString(L"bc", 2, nullptr, 0);
        AssertW(s4, L"aa");

        CStringW s5(L"x--y");
        s5.ReplaceSubString(L"--", 2, L"abcd", 4);
        AssertW(s5, L"xabcdy");

        CStringW s6(L"1 2 1");
        s6.ReplaceSubString(std::wstring_view(L"1"), std::wstring_view(L"9"));
        AssertW(s6, L"9 2 9");

        CStringW s7(L"abc");
        s7.ReplaceSubString(L"", 0, L"x", 1);
        AssertW(s7, L"abc");

        CStringW s8(L"abc");
        s8.ReplaceSubString(L"zz", 2, L"x", 1);
        AssertW(s8, L"abc");
    }

    //============================================================
    // MakeSpace / MakeRepeatedSequence
    //============================================================
    TEST_METHOD(TsMakeSpace)
    {
        CStringW s(L"abcdef");
        s.MakeSpace(2, 2);
        AssertW(s, L"ab  ");

        CStringW e;
        e.MakeSpace(3);
        AssertW(e, L"   ");
    }

    TEST_METHOD(TsMakeRepeatedSequence)
    {
        CStringW s;
        s.MakeRepeatedSequence(2, L"ab");
        AssertW(s, L"abab");
        s.MakeRepeatedSequence(3, L"xy", 1);
        AssertW(s, L"xxx");

        CStringW s2;
        s2.MakeRepeatedSequence(2, std::wstring_view(L"a"));
        AssertW(s2, L"aa");

        CStringW s3(L"Z");
        s3.MakeRepeatedSequence(2, L"ab", -1, 1);
        AssertW(s3, L"Zabab");
    }

    //============================================================
    // Insert / Erase
    //============================================================
    TEST_METHOD(TsInsert)
    {
        CStringW s(L"abcd");
        s.Insert(2, L"XY");
        AssertW(s, L"abXYcd");
        s.Insert(0, CStringW(L"!"));
        AssertW(s, L"!abXYcd");
        s.Insert(7, std::wstring(L"?"));
        AssertW(s, L"!abXYcd?");
        s.Insert(1, std::wstring_view(L"__"));
        AssertW(s, L"!__abXYcd?");

        WCHAR* p = s.Insert(1, 2);
        p[0] = L'1';
        p[1] = L'2';
        AssertW(s, L"!12__abXYcd?");

        s.InsertChar(0, L'@');
        AssertW(s, L"@!12__abXYcd?");
        s.InsertChar(s.Size(), L'#');
        AssertW(s, L"@!12__abXYcd?#");

        CStringW t(L"ab");
        t.Insert(2, L"cd");
        AssertW(t, L"abcd");
    }

    TEST_METHOD(TsErase)
    {
        CStringW s(L"abcdef");
        s.Erase(1, 2);
        AssertW(s, L"adef");
        s.Erase(0);
        AssertW(s, L"def");
        s.Erase(3, 0);
        AssertW(s, L"def");
        s.Erase(1, 2);
        AssertW(s, L"d");
    }

    //============================================================
    // Format / PushBackFormat
    //============================================================
    TEST_METHOD(TsFormat)
    {
        CStringW w;
        Assert::AreEqual(2, w.Format(L"%d", 42));
        AssertW(w, L"42");

        Assert::AreEqual(5, w.Format(L"%s-%d", L"abc", 9));
        AssertW(w, L"abc-9");

        std::wstring longText(300, L'x');
        Assert::AreEqual(300, (int)w.Format(L"%s", longText.c_str()));
        Assert::AreEqual(300, w.Size());
        Assert::IsTrue(wmemcmp(w.Data(), longText.data(), 300) == 0);

        CStringW keep(L"keep");
        Assert::AreEqual(0, keep.Format(L""));
        Assert::IsTrue(keep.IsEmpty());

        CStringA a;
        Assert::AreEqual(2, a.Format("%d", 17));
        AssertA(a, "17");
        Assert::AreEqual(5, a.Format("%s", "hello"));
        AssertA(a, "hello");

        CStringW fw = eck::Format(L"%d:%s", 5, L"x");
        AssertW(fw, L"5:x");
        CStringA fa = eck::Format("%d", 7);
        AssertA(fa, "7");
    }

    TEST_METHOD(TsPushBackFormat)
    {
        CStringW s(L"pre:");
        Assert::AreEqual(2, s.PushBackFormat(L"%d", 42));
        AssertW(s, L"pre:42");

        std::wstring longText(300, L'y');
        Assert::AreEqual(300, s.PushBackFormat(L"%s", longText.c_str()));
        Assert::AreEqual(6 + 300, s.Size());

        CStringW keep(L"keep");
        Assert::AreEqual(0, keep.PushBackFormat(L""));
        AssertW(keep, L"keep");

        Assert::AreEqual(0, keep.PushBackFormat(L"%"));
        AssertW(keep, L"keep");

        CStringA a("n:");
        Assert::AreEqual(3, a.PushBackFormat("%d", 123));
        AssertA(a, "n:123");
    }

    //============================================================
    // 数字转换附加接口
    //============================================================
    TEST_METHOD(TsPushBackNumber)
    {
        CStringW s;
        Assert::AreEqual((int)TcvResult::Ok, (int)s.PushBackNumber(123));
        AssertW(s, L"123");

        s.Clear();
        Assert::AreEqual((int)TcvResult::Ok, (int)s.PushBackNumber(-456));
        AssertW(s, L"-456");

        s.Clear();
        Assert::AreEqual((int)TcvResult::Ok, (int)s.PushBackNumber(255, 16, true));
        AssertW(s, L"FF");

        s.Clear();
        Assert::AreEqual((int)TcvResult::Ok, (int)s.PushBackNumber(5, 10, true, 3, L'0'));
        AssertW(s, L"005");

        CStringW f(L"v=");
        Assert::AreEqual((int)TcvResult::Ok, (int)f.PushBackNumber(1.25));
        double d{};
        Assert::AreEqual((int)TcvResult::Ok,
            (int)TcvToFloat(f.Data() + 2, (size_t)(f.Size() - 2), d).eResult);
        Assert::AreEqual(1.25, d, 1e-9);

        CStringW ti = eck::ToString(321);
        AssertW(ti, L"321");
        CStringW th = eck::ToString(255, 16, true);
        AssertW(th, L"FF");
        CStringW tf = eck::ToString(2.5);
        double d2{};
        Assert::AreEqual((int)TcvResult::Ok,
            (int)TcvToFloat(tf.Data(), (size_t)tf.Size(), d2).eResult);
        Assert::AreEqual(2.5, d2, 1e-9);
    }

    //============================================================
    // 查找
    //============================================================
    TEST_METHOD(TsFind)
    {
        CStringW s(L"abcabc");
        Assert::AreEqual(0, s.Find(L"abc"));
        Assert::AreEqual(3, s.Find(L"abc", -1, 1));
        Assert::AreEqual(4, s.Find(L"bc", -1, 2));
        Assert::AreEqual(-1, s.Find(L"xyz"));
        Assert::AreEqual(0, s.Find(L""));
        Assert::AreEqual(6, s.Find(L"", -1, 6));
        Assert::AreEqual(-1, s.Find(L"abc", -1, 7));

        CStringW sub(L"bc");
        Assert::AreEqual(1, s.Find(sub));
        Assert::AreEqual(4, s.Find(sub, 2));
        Assert::AreEqual(1, s.Find(std::wstring(L"bc")));
        Assert::AreEqual(1, s.Find(std::wstring_view(L"bc")));

        CStringW si(L"AbCaBc");
        Assert::AreEqual(0, si.FindI(L"abc"));
        Assert::AreEqual(3, si.FindI(L"abc", -1, 1));
        Assert::AreEqual(-1, si.FindI(L"xyz"));
        Assert::AreEqual(1, si.FindI(sub));
    }

    TEST_METHOD(TsRFind)
    {
        CStringW s(L"abcabc");
        Assert::AreEqual(3, s.RFind(L"abc"));
        Assert::AreEqual(0, s.RFind(L"abc", -1, 1));
        Assert::AreEqual(6, s.RFind(L""));
        Assert::AreEqual(-1, s.RFind(L"xyz"));

        CStringW sub(L"bc");
        Assert::AreEqual(4, s.RFind(sub));
        Assert::AreEqual(1, s.RFind(sub, 2));
        Assert::AreEqual(4, s.RFind(std::wstring(L"bc")));
        Assert::AreEqual(4, s.RFind(std::wstring_view(L"bc")));

        CStringW si(L"aBcaBc");
        Assert::AreEqual(3, si.RFindI(L"abc"));
        Assert::AreEqual(0, si.RFindI(L"abc", -1, 1));
        Assert::AreEqual(4, si.RFindI(sub));
    }

    TEST_METHOD(TsFindChar)
    {
        CStringW s(L"abcabc");
        Assert::AreEqual(1, s.FindChar(L'b'));
        Assert::AreEqual(4, s.FindChar(L'b', 2));
        Assert::AreEqual(0, s.FindChar(L'a'));
        Assert::AreEqual(-1, s.FindChar(L'z'));
        Assert::AreEqual(3, s.FindChar(L'a', 1));
        Assert::AreEqual(-1, s.FindChar(L'a', 6));

        Assert::AreEqual(4, s.RFindChar(L'b'));
        Assert::AreEqual(1, s.RFindChar(L'b', 2));
        Assert::AreEqual(3, s.RFindChar(L'a'));
        Assert::AreEqual(0, s.RFindChar(L'a', 0));
        Assert::AreEqual(-1, s.RFindChar(L'z'));

        CStringW empty;
        Assert::AreEqual(-1, empty.FindChar(L'a'));
        Assert::AreEqual(-1, empty.RFindChar(L'a'));
    }

    TEST_METHOD(TsFindCharSet)
    {
        CStringW t(L"abc,def");
        Assert::AreEqual(3, t.FindFirstOf(L","));
        Assert::AreEqual(3, t.FindFirstOf(L",;", 2));
        Assert::AreEqual(3, t.FindFirstOf(L",;", -1, 2));
        Assert::AreEqual(-1, t.FindFirstOf(L"z"));
        Assert::AreEqual(0, t.FindFirstOf(L"a"));
        Assert::AreEqual(-1, t.FindFirstOf(L",", -1, 4));

        CStringW u(L"  abc");
        Assert::AreEqual(2, u.FindFirstNotOf(L" "));
        Assert::AreEqual(2, u.FindFirstNotOf(L" ", -1, 2));
        Assert::AreEqual(0, u.FindFirstNotOf(L""));
        CStringW sp(L"   ");
        Assert::AreEqual(-1, sp.FindFirstNotOf(L" "));

        CStringW v(L"a,b,c");
        Assert::AreEqual(3, v.FindLastOf(L","));
        Assert::AreEqual(1, v.FindLastOf(L",", -1, 2));
        Assert::AreEqual(-1, v.FindLastOf(L",", -1, 0));
        Assert::AreEqual(-1, v.FindLastOf(L"z"));

        CStringW w(L"abc  ");
        Assert::AreEqual(2, w.FindLastNotOf(L" "));
        Assert::AreEqual(1, w.FindLastNotOf(L" ", -1, 1));
        Assert::AreEqual(-1, w.FindLastNotOf(L" abc"));
        Assert::AreEqual(4, w.FindLastNotOf(L""));
    }

    //============================================================
    // Trim
    //============================================================
    TEST_METHOD(TsTrim)
    {
        CStringW s(L"  ab  ");
        s.TrimLeft();
        AssertW(s, L"ab  ");
        s.TrimRight();
        AssertW(s, L"ab");

        CStringW s2(L"  ab  ");
        s2.TrimLeftRight();
        AssertW(s2, L"ab");

        CStringW s3(L"  \t\r\nabc\r\n  ");
        s3.TrimLeftRight();
        AssertW(s3, L"abc");

        CStringW all(L"   ");
        all.TrimLeftRight();
        Assert::IsTrue(all.IsEmpty());

        CStringW s4(L" a\tb c ");
        s4.TrimAll();
        AssertW(s4, L"abc");

        CStringW s5(L"abc");
        s5.TrimAll();
        AssertW(s5, L"abc");

        CStringW s6(L"   ");
        s6.TrimAll();
        Assert::IsTrue(s6.IsEmpty());

        CStringW full(L"\u3000ab\u3000");
        full.TrimLeftRight();
        AssertW(full, L"\u3000ab\u3000");

        CStringA a("  ab  ");
        a.TrimLeftRight();
        AssertA(a, "ab");
        CStringA a2(" a b ");
        a2.TrimAll();
        AssertA(a2, "ab");
    }

    //============================================================
    // IsStartWith / IsEndWith / SubString / SubSpan
    //============================================================
    TEST_METHOD(TsStartsWithEndsWith)
    {
        CStringW s(L"Hello.Txt");
        Assert::IsTrue(s.IsStartWith(L"Hello"));
        Assert::IsFalse(s.IsStartWith(L"hello"));
        Assert::IsTrue(s.IsStartWith(L"Hello.Txt"));
        Assert::IsFalse(s.IsStartWith(L"Hello.Txt!"));
        Assert::IsFalse(s.IsStartWith(L""));
        Assert::IsTrue(s.IsStartWith(std::wstring_view(L"He")));
        Assert::IsTrue(s.IsStartWithI(L"hello"));
        Assert::IsTrue(s.IsStartWithI(std::wstring_view(L"HELLO")));
        Assert::IsFalse(s.IsStartWithI(L"World"));

        Assert::IsTrue(s.IsEndWith(L".Txt"));
        Assert::IsFalse(s.IsEndWith(L".txt"));
        Assert::IsFalse(s.IsEndWith(L"!Hello.Txt"));
        Assert::IsFalse(s.IsEndWith(L""));
        Assert::IsTrue(s.IsEndWith(std::wstring_view(L"Txt")));
        Assert::IsTrue(s.IsEndWithI(L".txt"));
        Assert::IsTrue(s.IsEndWithI(std::wstring_view(L"TXT")));
        Assert::IsFalse(s.IsEndWithI(L"Hello"));
    }

    TEST_METHOD(TsSubString)
    {
        CStringW s(L"abcdef");
        AssertW(s.SubString(2, 3), L"cde");
        AssertW(s.SubString(2, -1), L"cdef");
        AssertW(s.SubString(0, 6), L"abcdef");
        AssertViewW(s.SubStringView(1, 2), L"bc");

        auto sp = s.SubSpan(1, 3);
        Assert::AreEqual((size_t)3, sp.size());
        Assert::IsTrue(sp.data() == s.Data() + 1);

        auto spMut = s.SubSpan(1, 2);
        spMut[0] = L'X';
        AssertW(s, L"aXcdef");

        const CStringW& cs = s;
        auto csp = cs.SubSpan(1, 2);
        AssertViewW(std::wstring_view(csp.data(), csp.size()), L"Xc");
    }

    //============================================================
    // 大小写与比较
    //============================================================
    TEST_METHOD(TsCaseAndCompare)
    {
        CStringW c(L"AbC123");
        c.ToLower();
        AssertW(c, L"abc123");
        c.ToUpper();
        AssertW(c, L"ABC123");

        CStringW nonAscii(L"\u4E16a");
        nonAscii.ToUpper();
        AssertW(nonAscii, L"\u4E16A");

        CStringW a(L"abc"), b(L"abd");
        Assert::AreEqual(0, a.Compare(L"abc"));
        Assert::AreEqual(0, a.Compare(std::wstring_view(L"abc")));
        Assert::IsTrue(a.Compare(b) < 0);
        Assert::IsTrue(b.Compare(a) > 0);
        Assert::IsTrue(a.Compare(L"ab") > 0);
        Assert::IsTrue(a.Compare(L"abcd") < 0);

        Assert::AreEqual(0, CStringW(L"ABC").CompareI(L"abc"));
        Assert::IsTrue(CStringW(L"abc").CompareI(L"ABD") < 0);
        Assert::IsTrue(CStringW(L"abd").CompareI(L"ABC") > 0);
        Assert::AreEqual(0, CStringW(L"AbC").CompareI(std::wstring_view(L"aBc")));
    }

    //============================================================
    // 运算符 / 哈希 / 字面量 / 迭代器
    //============================================================
    TEST_METHOD(TsOperators)
    {
        CStringW a(L"ab"), b(L"cd");
        AssertW(a + b, L"abcd");
        AssertW(a + L"cd", L"abcd");
        AssertW(a + (PCWSTR)nullptr, L"ab");

        Assert::IsTrue(a == L"ab");
        Assert::IsTrue(L"ab" == a);
        Assert::IsFalse(a == L"bc");
        Assert::IsFalse(a == (PCWSTR)nullptr);
        CStringW empty;
        Assert::IsTrue(empty == (PCWSTR)nullptr);
        Assert::IsTrue(a == CStringW(L"ab"));

        Assert::IsTrue((a <=> b) < 0);
        Assert::IsTrue((b <=> a) > 0);
        Assert::IsTrue((a <=> L"ab") == 0);
        Assert::IsTrue((L"ab" <=> a) == 0);
        Assert::IsTrue((a <=> (PCWSTR)nullptr) > 0);
        Assert::IsTrue(((PCWSTR)nullptr <=> a) < 0);
        Assert::IsTrue((empty <=> (PCWSTR)nullptr) == 0);
        Assert::IsTrue((a <=> CStringW(L"ab")) == 0);

        std::hash<CStringW> h;
        Assert::AreEqual(h(CStringW(L"abc")), h(CStringW(L"abc")));
        Assert::IsTrue(h(CStringW(L"abc")) != h(CStringW(L"abd")));
    }

    TEST_METHOD(TsLiterals)
    {
        using namespace eck::Literals;
        auto w = L"literal"_rs;
        auto a = "literal"_rs;
        AssertW(w, L"literal");
        AssertA(a, "literal");
    }

    TEST_METHOD(TsIteratorsAndViews)
    {
        CStringW s(L"abc");
        int sum = 0;
        for (WCHAR ch : s)
            sum += ch;
        Assert::AreEqual((int)(L'a' + L'b' + L'c'), sum);

        s.begin()[0] = L'z';
        AssertW(s, L"zbc");
        Assert::IsTrue(*s.rbegin() == L'c');

        const CStringW& cs = s;
        Assert::IsTrue(*(++cs.crbegin()) == L'b');

        std::wstring stdStr = s.ToStdString();
        Assert::IsTrue(stdStr == L"zbc");
        auto sv = s.ToStringView();
        AssertViewW(sv, L"zbc");
        auto sp = s.ToSpan();
        Assert::AreEqual((size_t)3, sp.size());
        Assert::IsTrue(sp.data() == s.Data());
    }

    TEST_METHOD(TsNtStringViews)
    {
        CStringW s(L"abc");
        auto nts = s.ToNtString();
        Assert::AreEqual((int)(3 * sizeof(WCHAR)), (int)nts.Length);
        Assert::AreEqual((int)(4 * sizeof(WCHAR)), (int)nts.MaximumLength);
        Assert::IsTrue(nts.Buffer == s.Data());

        auto ntsw = s.ToNtStringWritable();
        Assert::AreEqual((int)(3 * sizeof(WCHAR)), (int)ntsw.Length);
        Assert::AreEqual((int)(s.Capacity() * sizeof(WCHAR)), (int)ntsw.MaximumLength);
        Assert::IsTrue(ntsw.Buffer == s.Data());

        auto ntsb = s.ToNtStringBuffer();
        Assert::AreEqual((int)nts.Length, (int)ntsb.String.Length);
        Assert::IsTrue(ntsb.ByteBuffer.Buffer == (PUCHAR)s.Data());
        Assert::AreEqual(s.ByteCapacity(), (size_t)ntsb.ByteBuffer.Size);

        CStringA a("xy");
        auto ans = a.ToNtString();
        Assert::IsTrue(ans.Length == 2);
        Assert::IsTrue(ans.MaximumLength == 3);
        Assert::IsTrue(ans.Buffer == a.Data());
    }

    //============================================================
    // Attach / Detach
    //============================================================
    TEST_METHOD(TsAttachDetach)
    {
        const WCHAR* szLong = L"hello, this is a long enough string for heap storage";
        CStringW src(szLong);
        Assert::IsFalse(src.IsLocal());
        OWNED_RAW_BUFFER buf{};
        src.Detach(buf);
        Assert::AreEqual(0, src.Size());
        Assert::IsTrue(src.IsLocal());
        Assert::IsNotNull(src.Data());
        Assert::IsTrue(src.Data()[0] == L'\0');
        Assert::IsNotNull(buf.pData);
        Assert::AreEqual(wcslen(szLong) * sizeof(WCHAR), buf.cbValid);

        CStringW dst;
        dst.Attach(buf);
        Assert::IsFalse(dst.IsLocal());
        AssertW(dst, szLong);

        // 本地字符串 Detach 后容量不能等于 SSO 容量
        CStringW local(L"abc");
        OWNED_RAW_BUFFER buf2{};
        local.Detach(buf2);
        Assert::IsNotNull(buf2.pData);
        Assert::AreEqual((size_t)(3 * sizeof(WCHAR)), buf2.cbValid);
        Assert::IsTrue(buf2.cbCapacity / sizeof(WCHAR) != (size_t)CStringW::LocalBufferSize);

        CStringW dst2;
        dst2.Attach(buf2);
        Assert::IsFalse(dst2.IsLocal());
        AssertW(dst2, L"abc");
        Assert::AreEqual(3, dst2.Size());

        // Attach 空缓冲后保持合法的本地空串状态
        CStringW empty(L"xyz");
        OWNED_RAW_BUFFER nil{};
        empty.Attach(nil);
        Assert::IsTrue(empty.IsEmpty());
        Assert::IsTrue(empty.IsLocal());
        Assert::IsNotNull(empty.Data());
        Assert::IsTrue(empty.Data()[0] == L'\0');

        // 回归：外部缓冲容量小于 SSO 容量时，Reserve 得到的新容量不得等于 LocalBufferSize，
        // 否则 IsLocal() 误判为本地串，Data() 会返回 union 里存的堆指针字节
        {
            CStringA::TAllocator al{};
            const auto p = al.allocate(14);// 容量 14 < LocalBufferSize(16)
            memcpy(p, "abcdefgh", 9);
            OWNED_RAW_BUFFER sb{};
            sb.pData = p;
            sb.cbValid = 8;
            sb.cbCapacity = 14;
            CStringA s;
            s.Attach(sb);
            Assert::AreEqual(14, s.Capacity());
            s.Reserve(14);// ReserveReal(15)：奇数对齐到 16，恰好撞上 LocalBufferSize
            Assert::IsFalse(s.IsLocal());
            Assert::AreEqual(18, s.Capacity());
            AssertA(s, "abcdefgh");
        }
        {
            CStringW::TAllocator al{};
            const auto p = al.allocate(6);// 容量 6 < LocalBufferSize(8)
            p[0] = L'a';
            p[1] = L'b';
            p[2] = L'\0';
            OWNED_RAW_BUFFER sb{};
            sb.pData = p;
            sb.cbValid = 2 * sizeof(WCHAR);
            sb.cbCapacity = 6 * sizeof(WCHAR);
            CStringW s;
            s.Attach(sb);
            Assert::AreEqual(6, s.Capacity());
            s.Reserve(7);// ReserveReal(8) 撞上 LocalBufferSize
            Assert::IsFalse(s.IsLocal());
            Assert::AreEqual(10, s.Capacity());
            AssertW(s, L"ab");
        }
    }

    //============================================================
    // 路径辅助函数
    //============================================================
    TEST_METHOD(TsPazFindNameExt)
    {
        CStringW p(L"C:\\dir\\file.txt");
        Assert::AreEqual(7, p.PazFindFileName());
        Assert::AreEqual(11, p.PazFindExtension());

        CStringW noExt(L"C:\\dir\\file");
        Assert::AreEqual(7, noExt.PazFindFileName());
        Assert::AreEqual(-1, noExt.PazFindExtension());

        CStringW plain(L"file.txt");
        Assert::AreEqual(-1, plain.PazFindFileName());
        Assert::AreEqual(4, plain.PazFindExtension());

        CStringW dotFile(L".gitignore");
        Assert::AreEqual(-1, dotFile.PazFindExtension());

        Assert::AreEqual(-1, CStringW(L"/").PazFindFileName());
        Assert::AreEqual(-1, CStringW(L"\\").PazFindFileName());
        Assert::AreEqual(-1, CStringW(L"C:\\").PazFindFileName());
        Assert::AreEqual(-1, CStringW().PazFindFileName());
    }

    TEST_METHOD(TsPazModifyNameExt)
    {
        CStringW p(L"C:\\dir\\file.txt");
        Assert::IsTrue(p.PazRemoveExtension());
        AssertW(p, L"C:\\dir\\file");
        Assert::IsFalse(p.PazRemoveExtension());

        CStringW p2(L"C:\\dir\\file.txt");
        p2.PazRenameExtension(L".md");
        AssertW(p2, L"C:\\dir\\file.md");

        CStringW p3(L"C:\\dir\\file");
        p3.PazRenameExtension(L".md");
        AssertW(p3, L"C:\\dir\\file.md");

        CStringW p4(L"C:\\dir\\file.txt");
        Assert::IsTrue(p4.PazRenameFileName(L"new.txt"));
        AssertW(p4, L"C:\\dir\\new.txt");

        CStringW p5(L"C:\\dir\\file.txt");
        Assert::IsTrue(p5.PazRemoveFileName());
        AssertW(p5, L"C:\\dir");

        CStringW p6(L"file.txt");
        Assert::IsFalse(p6.PazRemoveFileName());
        Assert::IsFalse(p6.PazRenameFileName(L"x.txt"));
        AssertW(p6, L"file.txt");
    }

    TEST_METHOD(TsPazSlashOps)
    {
        CStringW a(L"C:\\dir");
        Assert::IsFalse(a.PazAddBackslash());
        AssertW(a, L"C:\\dir\\");
        Assert::IsTrue(a.PazAddBackslash());
        AssertW(a, L"C:\\dir\\");

        Assert::IsTrue(a.PazRemoveBackslash());
        AssertW(a, L"C:\\dir");
        Assert::IsFalse(a.PazRemoveBackslash());

        CStringW empty;
        Assert::IsFalse(empty.PazAddBackslash());
        Assert::IsTrue(empty.IsEmpty());
        Assert::IsFalse(empty.PazRemoveBackslash());

        CStringW slash(L"C:/dir/file");
        Assert::IsFalse(slash.PazRemoveBackslash());
        slash.PazConvertToBackslash();
        AssertW(slash, L"C:\\dir\\file");
        slash.PazConvertToSlash();
        AssertW(slash, L"C:/dir/file");
    }

    TEST_METHOD(TsPazFindFileNameRangeAndTrim)
    {
        CStringW p(L"C:\\dir\\file.txt");
        int pos0, pos1;
        p.PazFindFileName(false, pos0, pos1);
        Assert::AreEqual(7, pos0);
        Assert::AreEqual(11, pos1);

        p.PazFindFileName(true, pos0, pos1);
        Assert::AreEqual(7, pos0);
        Assert::AreEqual(15, pos1);

        CStringW p2(L"C:\\dir\\file");
        p2.PazFindFileName(false, pos0, pos1);
        Assert::AreEqual(7, pos0);
        Assert::AreEqual(11, pos1);

        CStringW p3(L"C:\\dir\\file.txt");
        Assert::IsTrue(p3.PazTrimToFileName());
        AssertW(p3, L"file");

        CStringW p4(L"C:\\dir\\file.txt");
        Assert::IsTrue(p4.PazTrimToFileName(true));
        AssertW(p4, L"file.txt");

        CStringW name;
        CStringW p5(L"C:\\dir\\file.txt");
        Assert::IsTrue(p5.PazTrimToFileName(name));
        AssertW(name, L"file");
        CStringW name2;
        Assert::IsTrue(p5.PazTrimToFileName(name2, true));
        AssertW(name2, L"file.txt");
    }

    TEST_METHOD(TsPazLegalize)
    {
        CStringW s(L"a/b\\c:d*e?f\"g<h>i|j.k");
        s.PazLegalize();
        AssertW(s, L"a_b_c_d_e_f_g_h_i_j.k");

        CStringW s2(L"a/b.c");
        s2.PazLegalize(L'_', true);
        AssertW(s2, L"a_b_c");

        CStringW s3(L"a/b.c");
        s3.PazLegalize(L'-', false);
        AssertW(s3, L"a-b.c");

        CStringA a("a/b.c");
        a.PazLegalize();
        AssertA(a, "a_b.c");
        a.PazLegalize('_', true);
        AssertA(a, "a_b_c");
    }

    TEST_METHOD(TsPazParseCommandLine)
    {
        CStringW empty;
        const WCHAR* pFile = nullptr;
        const WCHAR* pParam = nullptr;
        int cchFile = -1, cchParam = -1;
        Assert::AreEqual((HRESULT)S_FALSE,
            empty.PazParseCommandLine(pFile, cchFile, pParam, cchParam));
        Assert::IsNull(pFile);
        Assert::IsNull(pParam);
        Assert::AreEqual(0, cchFile);
        Assert::AreEqual(0, cchParam);

        CStringW cmd(L"\"C:\\a b\\app.exe\" -x \"y z\"");
        std::wstring_view svFile, svParam;
        Assert::IsTrue(SUCCEEDED(cmd.PazParseCommandLine(svFile, svParam)));
        Assert::AreEqual((size_t)14, svFile.size());
        Assert::AreEqual(0, wcsncmp(svFile.data(), L"C:\\a b\\app.exe", 14));
        Assert::AreEqual((size_t)8, svParam.size());
        Assert::AreEqual(0, wcsncmp(svParam.data(), L"-x \"y z\"", 8));

        CStringW cmd2(L"notepad.exe file.txt");
        Assert::IsTrue(SUCCEEDED(cmd2.PazParseCommandLine(svFile, svParam)));
        Assert::AreEqual((size_t)11, svFile.size());
        Assert::AreEqual(0, wcsncmp(svFile.data(), L"notepad.exe", 11));
        Assert::AreEqual((size_t)8, svParam.size());
        Assert::AreEqual(0, wcsncmp(svParam.data(), L"file.txt", 8));

        CStringW cmd3(L"notepad.exe");
        Assert::IsTrue(SUCCEEDED(cmd3.PazParseCommandLine(svFile, svParam)));
        Assert::AreEqual((size_t)11, svFile.size());
        Assert::AreEqual((size_t)0, svParam.size());

        CStringW bad(L"\"C:\\a");
        Assert::IsTrue(FAILED(bad.PazParseCommandLine(svFile, svParam)));
    }

    TEST_METHOD(TsPazParseCommandLineAndCut)
    {
        CStringW cmd(L"\"C:\\a b\\app.exe\" -x \"y z\"");
        std::wstring_view svFile, svParam;
        Assert::IsTrue(SUCCEEDED(cmd.PazParseCommandLineAndCut(svFile, svParam)));
        Assert::AreEqual(0, wcscmp(svFile.data(), L"C:\\a b\\app.exe"));
        Assert::AreEqual(0, wcscmp(svParam.data(), L"-x \"y z\""));

        WCHAR buf[64]{};
        wcscpy_s(buf, L"app.exe arg");
        WCHAR* pFile = nullptr;
        WCHAR* pParam = nullptr;
        int cchFile = 0, cchParam = 0;
        Assert::IsTrue(SUCCEEDED(eck::PazParseCommandLineAndCut(
            buf, (int)wcslen(buf), pFile, cchFile, pParam, cchParam)));
        Assert::AreEqual(0, wcscmp(buf, L"app.exe"));
        Assert::AreEqual(7, cchFile);
        Assert::AreEqual(0, wcscmp(pParam, L"arg"));
        Assert::AreEqual(3, cchParam);

        CStringW cmd2(L"tool.exe /q");
        WCHAR* pFile2 = nullptr;
        WCHAR* pParam2 = nullptr;
        Assert::IsTrue(SUCCEEDED(cmd2.PazParseCommandLineAndCut(
            pFile2, cchFile, pParam2, cchParam)));
        Assert::AreEqual(0, wcscmp(pFile2, L"tool.exe"));
        Assert::AreEqual(0, wcscmp(pParam2, L"/q"));

        CStringA cmdA("\"a b.exe\" arg");
        std::string_view svFileA, svParamA;
        Assert::IsTrue(SUCCEEDED(cmdA.PazParseCommandLineAndCut(svFileA, svParamA)));
        Assert::AreEqual(0, strcmp(svFileA.data(), "a b.exe"));
        Assert::AreEqual(0, strcmp(svParamA.data(), "arg"));
    }

    //============================================================
    // 编码转换
    //============================================================
    TEST_METHOD(TsEncodingConversions)
    {
        auto a = eck::EcdWideToMultiByte(L"Hello");
        AssertA(a, "Hello");
        auto w = eck::EcdMultiByteToWide("World");
        AssertW(w, L"World");

        CStringA a2;
        eck::EcdWideToMultiByte(a2, L"ABCD", 2);
        AssertA(a2, "AB");

        CStringW w2;
        eck::EcdMultiByteToWide(w2, "XYZ", 2);
        AssertW(w2, L"XY");

        CStringA a3("pre");
        eck::EcdWideToMultiByte(a3, L"!");
        AssertA(a3, "pre!");

        // 默认 cch=-1 与显式长度都必须写入正确内容（不能只让 Size 对而内容是未初始化）
        CStringW full;
        eck::LcsToFullWidth(full, L"ABC");
        Assert::AreEqual(3, full.Size());
        Assert::AreEqual(3, (int)TcsLength(full.Data()));// 结尾有 NULL，长度须自洽
        Assert::AreEqual<UINT>(0xFF21, full[0]);
        Assert::AreEqual<UINT>(0xFF22, full[1]);
        Assert::AreEqual<UINT>(0xFF23, full[2]);
        CStringW half;
        eck::LcsToHalfWidth(half, full.Data(), full.Size());
        Assert::AreEqual(3, half.Size());
        AssertW(half, L"ABC");
        CStringW half2;
        eck::LcsToHalfWidth(half2, full.Data());// 默认 cch=-1
        Assert::AreEqual(3, half2.Size());
        AssertW(half2, L"ABC");
        // 空串与空长度
        CStringW w3(L"pre");
        eck::LcsToFullWidth(w3, L"");
        AssertW(w3, L"pre");
        eck::LcsToFullWidth(w3, L"AB", 0);
        AssertW(w3, L"pre");
        // 追加语义
        eck::LcsToFullWidth(w3, L"A");
        Assert::AreEqual(4, w3.Size());
        Assert::AreEqual<UINT>(0xFF21, w3[3]);
    }
};

TS_NS_END