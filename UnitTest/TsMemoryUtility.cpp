#include "pch.h"
#include "../eck/MemoryUtility.h"

using namespace eck;

TS_NS_BEGIN

TEST_CLASS(TsMemoryUtility)
{
public:
    //============================================================
    // MemCopy
    //============================================================
    TEST_METHOD(MemCopyZeroLengthAllowsNull)
    {
        // 数量为 0 时允许空指针，不应触发内存访问，且返回 Dst
        Assert::IsTrue(MemCopy((void*)nullptr, nullptr, 0) == nullptr);
        Assert::IsTrue(MemCopy((void*)nullptr, (PCVOID)"abc", 0) == nullptr);
        char szBuf[]{ 'a', 'b', 'c', '\0' };
        Assert::IsTrue(MemCopy(szBuf, nullptr, 0) == szBuf);
        Assert::IsTrue(memcmp(szBuf, "abc", 4) == 0);// 内容未被修改
    }

    TEST_METHOD(MemCopyBasic)
    {
        char szDst[8]{};
        const char szSrc[]{ "abcdef" };
        auto p = MemCopy(szDst, szSrc, 6);
        Assert::IsTrue(p == szDst);
        Assert::IsTrue(memcmp(szDst, "abcdef", 6) == 0);
        Assert::AreEqual('\0', szDst[6]);
    }

    TEST_METHOD(MemCopyTypedPointers)
    {
        WCHAR szDst[4]{};
        Assert::IsTrue(MemCopy(szDst, L"ab", 2 * sizeof(WCHAR)) == szDst);
        Assert::IsTrue(wcscmp(szDst, L"ab") == 0);

        BYTE byDst[4]{};
        const std::vector<BYTE> vSrc{ 1, 2, 3 };
        Assert::IsTrue(MemCopy(byDst, vSrc.data(), vSrc.size()) == byDst);
        Assert::AreEqual(BYTE(1), byDst[0]);
        Assert::AreEqual(BYTE(3), byDst[2]);
    }

    TEST_METHOD(MemCopyEmptyContainer)
    {
        // 空容器 data() 可能为空指针，数量为 0 时可直接传入
        const std::vector<BYTE> vSrc;
        BYTE byDst[4]{ 1, 2, 3, 4 };
        Assert::IsTrue(MemCopy(byDst, vSrc.data(), vSrc.size()) == byDst);
        Assert::AreEqual(BYTE(1), byDst[0]);
    }

    //============================================================
    // MemMove
    //============================================================
    TEST_METHOD(MemMoveZeroLengthAllowsNull)
    {
        Assert::IsTrue(MemMove((void*)nullptr, nullptr, 0) == nullptr);
        char szBuf[]{ 'a', '\0' };
        Assert::IsTrue(MemMove((void*)nullptr, szBuf, 0) == nullptr);
        Assert::IsTrue(MemMove(szBuf, nullptr, 0) == szBuf);
        Assert::AreEqual('a', szBuf[0]);
    }

    TEST_METHOD(MemMoveOverlapForward)
    {
        char szBuf[]{ "abcdef" };
        auto p = MemMove(szBuf + 1, szBuf, 5);
        Assert::IsTrue(p == szBuf + 1);
        Assert::IsTrue(memcmp(szBuf, "aabcde", 6) == 0);
    }

    TEST_METHOD(MemMoveOverlapBackward)
    {
        char szBuf[]{ "abcdef" };
        auto p = MemMove(szBuf, szBuf + 2, 4);
        Assert::IsTrue(p == szBuf);
        Assert::IsTrue(memcmp(szBuf, "cdefef", 6) == 0);
    }

    TEST_METHOD(MemMoveEmptyContainer)
    {
        std::vector<BYTE> vSrc;
        std::vector<BYTE> vDst(3, 7);
        Assert::IsTrue(MemMove(vDst.data(), vSrc.data(), vSrc.size()) == vDst.data());
        Assert::AreEqual(BYTE(7), vDst[0]);
    }

    //============================================================
    // MemSet / MemZero
    //============================================================
    TEST_METHOD(MemSetBasic)
    {
        BYTE buf[6]{};
        Assert::IsTrue(MemSet(buf, 0xAB, 4) == buf);
        Assert::AreEqual(BYTE(0xAB), buf[0]);
        Assert::AreEqual(BYTE(0xAB), buf[3]);
        Assert::AreEqual(BYTE(0), buf[4]);

        // 长度为 0 时允许空指针
        Assert::IsTrue(MemSet((void*)nullptr, 1, 0) == nullptr);
    }

    TEST_METHOD(MemZeroBasic)
    {
        BYTE buf[4]{ 1, 2, 3, 4 };
        Assert::IsTrue(MemZero(buf, 3) == buf);
        Assert::AreEqual(BYTE(0), buf[0]);
        Assert::AreEqual(BYTE(0), buf[2]);
        Assert::AreEqual(BYTE(4), buf[3]);

        Assert::IsTrue(MemZero((void*)nullptr, 0) == nullptr);
        std::vector<BYTE> v;
        Assert::IsTrue(MemZero(v.data(), v.size()) == v.data());
    }

    //============================================================
    // MemCompare / MemCompare2 / MemEqual / MemEqual2
    //============================================================
    TEST_METHOD(MemCompareBasic)
    {
        const char a[] = "abc";
        const char b[] = "abd";
        Assert::AreEqual(0, MemCompare(a, a, 3));
        Assert::IsTrue(MemCompare(a, b, 3) < 0);
        Assert::IsTrue(MemCompare(b, a, 3) > 0);
        Assert::AreEqual(0, MemCompare(a, b, 2));
        Assert::AreEqual(0, MemCompare(nullptr, nullptr, 0));
    }

    TEST_METHOD(MemCompare2Basic)
    {
        Assert::AreEqual(0, MemCompare2("ab", "ab", 2, 2));
        Assert::IsTrue(MemCompare2("ab", "abc", 2, 3) < 0);
        Assert::IsTrue(MemCompare2("abc", "ab", 3, 2) > 0);
        Assert::IsTrue(MemCompare2("abc", "abd", 3, 3) < 0);
        Assert::IsTrue(MemCompare2("abd", "abc", 3, 3) > 0);
        Assert::AreEqual(0, MemCompare2(nullptr, nullptr, 0, 0));
    }

    TEST_METHOD(MemEqualBasic)
    {
        Assert::IsTrue(MemEqual("abc", "abc", 3));
        Assert::IsFalse(MemEqual("abc", "abd", 3));
        Assert::AreEqual(true, MemEqual(nullptr, nullptr, 0));

        Assert::IsTrue(MemEqual2("abc", "abc", 3, 3));
        Assert::IsFalse(MemEqual2("abc", "abc", 3, 2));
        Assert::IsFalse(MemEqual2("abc", "abd", 3, 3));
        Assert::IsTrue(MemEqual2(nullptr, nullptr, 0, 0));
    }

    //============================================================
    // MemMemory / MemRMemory
    //============================================================
    TEST_METHOD(MemMemoryBasic)
    {
        const char* text = "xxabcxxabc";
        Assert::IsTrue(MemMemory(text, 10, "abc", 3) == text + 2);
        Assert::IsTrue(MemMemory(text + 3, 7, "abc", 3) == text + 7);
        Assert::IsNull(MemMemory(text, 10, "abd", 3));
        Assert::IsNull(MemMemory(text, 2, "abc", 3));      // Len < SubLen
        Assert::IsNull(MemMemory(text, 4, "abc", 3));      // 长度不足容纳完整子串
        Assert::IsTrue(MemMemory(text, 10, text, 0) == text);   // 空模式
        Assert::IsTrue(MemMemory(text, 0, nullptr, 0) == text);
        Assert::IsNull(MemMemory(text, 0, "a", 1));

        // 曾因指针步进错误跳过匹配起始位置
        const char overlap[] = "aab";
        Assert::IsTrue(MemMemory(overlap, 3, "ab", 2) == overlap + 1);

        // 二进制数据（含嵌入 0）
        const BYTE bin[]{ 'a', 0, 'b', 0, 'c' };
        const BYTE pat[]{ 0, 'b' };
        Assert::IsTrue(MemMemory(bin, 5, pat, 2) == bin + 1);
    }

    TEST_METHOD(MemRMemoryBasic)
    {
        const char* text = "abab";
        Assert::IsTrue(MemRMemory(text, 4, "ab", 2) == text + 2);
        Assert::IsTrue(MemRMemory(text, 4, "ab", 2, 1) == text + 0);
        Assert::IsTrue(MemRMemory(text, 4, "ab", 2, 2) == text + 2);
        Assert::IsTrue(MemRMemory(text, 4, "ba", 2) == text + 1);
        Assert::IsNull(MemRMemory(text, 4, "xy", 2));
        Assert::IsNull(MemRMemory(text, 4, "abc", 3));
        Assert::IsTrue(MemRMemory(text, 4, text, 0) == text + 4);
        Assert::IsTrue(MemRMemory(text, 4, text, 0, 2) == text + 2);
        Assert::IsTrue(MemRMemory(text, 4, text, 0, 0) == text);
        Assert::IsTrue(MemRMemory(text, 4, nullptr, 0) == text + 4);

        const char overlap[] = "aab";
        Assert::IsTrue(MemRMemory(overlap, 3, "ab", 2) == overlap + 1);
    }

    //============================================================
    // FindMemory / RFindMemory
    //============================================================
    TEST_METHOD(FindMemoryBasic)
    {
        const char* text = "xxabcxxabc";
        Assert::AreEqual((size_t)2, FindMemory(text, 10, "abc", 3));
        Assert::AreEqual((size_t)2, FindMemory(text, 10, "abc", 3, 2));
        Assert::AreEqual((size_t)7, FindMemory(text, 10, "abc", 3, 3));
        Assert::AreEqual(SIZE_MAX, FindMemory(text, 10, "abc", 3, 8));
        Assert::AreEqual(SIZE_MAX, FindMemory(text, 10, "zzz", 3));
        Assert::AreEqual(SIZE_MAX, FindMemory(text, 10, "abc", 3, 11));   // posStart > cbMain

        // 空模式返回 posStart
        Assert::AreEqual((size_t)0, FindMemory(text, 10, "abc", 0));
        Assert::AreEqual((size_t)5, FindMemory(text, 10, "abc", 0, 5));
    }

    TEST_METHOD(RFindMemoryBasic)
    {
        const char* text = "xxabcxxabc";
        Assert::AreEqual((size_t)7, RFindMemory(text, 10, "abc", 3));
        Assert::AreEqual((size_t)2, RFindMemory(text, 10, "abc", 3, 3));
        Assert::AreEqual((size_t)7, RFindMemory(text, 10, "abc", 3, 8));
        Assert::AreEqual(SIZE_MAX, RFindMemory(text, 10, "abc", 3, 1));
        Assert::AreEqual(SIZE_MAX, RFindMemory(text, 10, "zzz", 3));

        // 空模式返回 min(posStart, cbMain)
        Assert::AreEqual((size_t)10, RFindMemory(text, 10, "abc", 0));
        Assert::AreEqual((size_t)4, RFindMemory(text, 10, "abc", 0, 4));
    }

    //============================================================
    // SplitMemory
    //============================================================
    TEST_METHOD(SplitMemoryBasic)
    {
        const char text[] = "a,b,c";
        const size_t cb = strlen(text);
        std::vector<std::string> parts;
        auto proc = [&parts](const char* p, auto n) noexcept
        {
            parts.emplace_back(p, (size_t)n);
        };
        SplitMemory(text, cb, ",", 1, 0, proc);
        Assert::AreEqual((size_t)3, parts.size());
        Assert::IsTrue(parts[0] == "a" && parts[1] == "b" && parts[2] == "c");

        // 无分隔符
        const char text2[] = "abc";
        parts.clear();
        SplitMemory(text2, strlen(text2), ",", 1, 0, proc);
        Assert::AreEqual((size_t)1, parts.size());
        Assert::IsTrue(parts[0] == "abc");

        // 空分段
        const char text3[] = ",a,,";
        parts.clear();
        SplitMemory(text3, strlen(text3), ",", 1, 0, proc);
        Assert::AreEqual((size_t)4, parts.size());
        Assert::IsTrue(parts[0].empty() && parts[1] == "a" && parts[2].empty() && parts[3].empty());

        // 多字节分隔符
        const char text4[] = "a::b::c";
        parts.clear();
        SplitMemory(text4, strlen(text4), "::", 2, 0, proc);
        Assert::AreEqual((size_t)3, parts.size());
        Assert::IsTrue(parts[0] == "a" && parts[1] == "b" && parts[2] == "c");

        // 限制分段数
        const char text5[] = "a,b,c,d";
        parts.clear();
        SplitMemory(text5, strlen(text5), ",", 1, 2, proc);
        Assert::AreEqual((size_t)2, parts.size());
        Assert::IsTrue(parts[0] == "a" && parts[1] == "b");
    }

    TEST_METHOD(SplitMemoryCallbackAndEmptyDivider)
    {
        const char text[] = "a,b,c";
        const size_t cb = strlen(text);

        // 回调返回 false 时提前终止（与 SplitString 约定一致）
        int count = 0;
        SplitMemory(text, cb, ",", 1, 0,
            [&count](const char*, auto) noexcept { return ++count < 2; });
        Assert::AreEqual(2, count);

        // 返回 void 的回调也可用
        int total = 0;
        SplitMemory(text, cb, ",", 1, 0,
            [&total](const char*, auto n) noexcept { total += (int)n; });
        Assert::AreEqual(3, total);

        // 空分隔符：整段作为单个分段，不无限循环
        std::vector<std::string> parts;
        SplitMemory(text, cb, "", 0, 0,
            [&parts](const char* p, auto n) noexcept { parts.emplace_back(p, (size_t)n); });
        Assert::AreEqual((size_t)1, parts.size());
        Assert::IsTrue(parts[0] == "a,b,c");
    }
};

TS_NS_END
