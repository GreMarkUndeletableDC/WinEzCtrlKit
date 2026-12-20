#pragma once
#include "../../eck/KwTessellation.h"
#include "WpfCompat.h"

ECK_MIL_TESS_NAMESPACE_BEGIN
namespace Kw = eck::Kw;

HRESULT TessellateGeometry(
    _In_ Kw::ITessellationHost* pHost,
    Kw::TessellationMode eMode) noexcept;
ECK_MIL_TESS_NAMESPACE_END