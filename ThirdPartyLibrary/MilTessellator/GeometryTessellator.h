#pragma once
#include "../../eck/ITessellationHost.h"
#include "WpfCompat.h"

ECK_MIL_TESS_NAMESPACE_BEGIN
HRESULT TessellateGeometry(
    _In_ ::eck::Kw::ITessellationHost* pHost,
    ::eck::Kw::TessellationMode eMode) noexcept;
ECK_MIL_TESS_NAMESPACE_END