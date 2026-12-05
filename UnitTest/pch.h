#pragma once
#include "..\eck\ECK.h"
#include "CppUnitTest.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

#define TS_NS_BEGIN     namespace Ts {
#define TS_NS_END       }

#undef EckAssert
#define EckAssert(x)    (void)(!!(x) || (DebugBreak(), 0))
#undef EckDbgBreak
#define EckDbgBreak()   DebugBreak()
/*
#include "pch.h"

TS_NS_BEGIN
TEST_CLASS(Ts)
{
public:
    TEST_METHOD(Ts)
    {
    }
};
TS_NS_END
*/