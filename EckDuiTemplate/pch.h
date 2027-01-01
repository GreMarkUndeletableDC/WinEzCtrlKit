#pragma once
#define _CRTDBG_MAP_ALLOC   1
#define ECK_OPT_DCOMP       1
#define ECK_OPT_DCOMP_WIN10 1

#include "eck\PchInclude.h"
#include "eck\SystemHelper.h"
#include "eck\CLinearLayout.h"
#include "eck\DuiButton.h"
#include "eck\DuiEdit.h"

using eck::PCVOID;
using eck::PCBYTE;
using eck::SafeRelease;
using eck::DpiScale;
using eck::ComPtr;

namespace Dui = eck::Dui;