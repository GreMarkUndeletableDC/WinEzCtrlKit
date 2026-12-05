#pragma once
#include "../../eck/ITessellationHost.h"
#include "WpfCompat.h"

ECK_MIL_TESS_NAMESPACE_BEGIN
HRESULT TessellateGeometry(
    ::eck::Kw::ITessellationHost* pHost,
    ::eck::Kw::TessellationMode mode) noexcept;
ECK_MIL_TESS_NAMESPACE_END