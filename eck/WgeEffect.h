#pragma once
#include "CString.h"
#include "ComPtr.h"
#include "CInspectable.h"

#include <windows.graphics.effects.interop.h>
#include <d2d1effects_2.h>

ECK_NAMESPACE_BEGIN
namespace wge = ABI::Windows::Graphics::Effects;

template<class T>
inline HRESULT WgeMakePropertyValue(
    _Out_ ABI::Windows::Foundation::IPropertyValue*& pValue,
    _In_ ABI::Windows::Foundation::IPropertyValueStatics* pFactory,
    const T& Value) noexcept
{
    pValue = nullptr;
    HRESULT hr;
    ComPtr<IInspectable> pObject;
    if constexpr (std::is_same_v<T, bool>)
        hr = pFactory->CreateBoolean(Value, &pObject);
    else if constexpr (std::is_same_v<T, int32_t>)
        hr = pFactory->CreateInt32(Value, &pObject);
    else if constexpr (std::is_same_v<T, uint32_t>)
        hr = pFactory->CreateUInt32(Value, &pObject);
    else if constexpr (std::is_same_v<T, float>)
        hr = pFactory->CreateSingle(Value, &pObject);
    else if constexpr (
        std::is_same_v<T, D2D1_POINT_2F> ||
        std::is_same_v<T, D2D1_RECT_F> ||
        std::is_same_v<T, D2D1_SIZE_F> ||
        std::is_same_v<T, D2D1_COLOR_F> ||
        std::is_same_v<T, D2D1_VECTOR_2F> ||
        std::is_same_v<T, D2D1_VECTOR_3F> ||
        std::is_same_v<T, D2D1_VECTOR_4F> ||
        std::is_same_v<T, D2D1_MATRIX_3X2_F> ||
        std::is_same_v<T, D2D1_MATRIX_4X3_F> ||
        std::is_same_v<T, D2D1_MATRIX_4X4_F> ||
        std::is_same_v<T, D2D1_MATRIX_5X4_F> ||
        std::is_same_v<T, D2D1::Matrix3x2F> ||
        std::is_same_v<T, D2D1::Matrix4x3F> ||
        std::is_same_v<T, D2D1::Matrix4x4F> ||
        std::is_same_v<T, D2D1::Matrix5x4F>)
    {
        hr = pFactory->CreateSingleArray(
            sizeof(Value) / sizeof(float),
            (float*)&Value,
            &pObject);
    }
    else if constexpr (std::is_enum_v<T>)// 枚举类型必须指定为UINT32
        hr = pFactory->CreateUInt32((UINT32)Value, &pObject);
    else
        static_assert(!sizeof(T), "Unsupported type");

    if (pObject)
        hr = pObject->QueryInterface(&pValue);
    return hr;
}

// 实现IGraphicsEffectD2D1Interop::GetEffectId
#define ECK_WGE_IMPL_CLSID(Clsid)           \
    STDMETHODIMP GetEffectId(CLSID* pclsid) \
    {                                       \
        if (!pclsid)                        \
            return E_POINTER;               \
        *pclsid = Clsid;                    \
        return S_OK;                        \
    }

struct WGE_FX_PROPERTY_MAPPING
{
    PCWSTR pszName{};
    UINT idx{};
    wge::GRAPHICS_EFFECT_PROPERTY_MAPPING eMapping{ wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_DIRECT };
};

// 实现IGraphicsEffectD2D1Interop::GetNamedPropertyMapping
// 必须为将进行动画处理的属性设置映射关系
#define ECK_WGE_IMPL_PROPMAPPING(MappingArray)            \
    STDMETHODIMP GetNamedPropertyMapping(                 \
        PCWSTR pszName,                                   \
        UINT* pidx,                                       \
        wge::GRAPHICS_EFFECT_PROPERTY_MAPPING* peMapping) \
    {                                                     \
        if (pidx) *pidx = 0;                              \
        if (peMapping)                                    \
            *peMapping = wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_UNKNOWN; \
        if (!pszName || !pidx || !peMapping)              \
            return E_POINTER;                             \
        for (const auto& e : MappingArray)                \
        {                                                 \
            if (TcsEqualI(pszName, e.pszName))            \
            {                                             \
                *pidx = e.idx;                            \
                *peMapping = e.eMapping;                  \
                return S_OK;                              \
            }                                             \
        }                                                 \
        return E_INVALIDARG;                              \
    }

// 实现IGraphicsEffectD2D1Interop::GetNamedPropertyMapping为E_INVALIDARG
#define ECK_WGE_IMPL_NO_PROPMAPPING()                     \
    STDMETHODIMP GetNamedPropertyMapping(                 \
        PCWSTR pszName, UINT* pidx,                       \
        wge::GRAPHICS_EFFECT_PROPERTY_MAPPING* peMapping) \
    {                                                     \
        if (pidx) *pidx = 0;                              \
        if (peMapping)                                    \
            *peMapping = wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_UNKNOWN; \
        if (!pszName || !pidx || !peMapping)              \
            return E_POINTER;                             \
        return E_INVALIDARG;                              \
    }

#define ECK_WGE_IMPL(Clsid)                     \
    ECK_WGE_IMPL_CLSID(Clsid)                   \
    ECK_WGE_IMPL_NO_PROPMAPPING()

#define ECK_WGE_IMPL2(Clsid, MappingArray)      \
    ECK_WGE_IMPL_CLSID(Clsid)                   \
    ECK_WGE_IMPL_PROPMAPPING(MappingArray)

class CWgeEffectBase;

ECK_DEF_INSPECTABLE_IIDS(
    CWgeEffectBase,
    wge::IGraphicsEffect,
    wge::IGraphicsEffectSource);

// Property索引对应D2D效果属性常量值
// Source索引对应D2D效果输入索引
// WARNING 调用方负责将所有属性对号入座设置，不得缺省
class CWgeEffectBase : public CInspectable<CWgeEffectBase,
    wge::IGraphicsEffect,
    wge::IGraphicsEffectSource,
    wge::IGraphicsEffectD2D1Interop>
{
private:
    using IPropertyValue = ABI::Windows::Foundation::IPropertyValue;

    CStringW m_rsName{};
    std::vector<ComPtr<wge::IGraphicsEffectSource>> m_vSource{};
    std::vector<ComPtr<IPropertyValue>> m_vProp{};
public:
    virtual ~CWgeEffectBase() = default;

    // ***IGraphicsEffect***

    STDMETHODIMP get_Name(HSTRING* phsName) override
    {
        if (!phsName)
            return E_POINTER;
        return WindowsCreateString(m_rsName.Data(), m_rsName.Size(), phsName);
    }

    STDMETHODIMP put_Name(HSTRING hsName) override
    {
        UINT32 cch;
        const auto p = WindowsGetStringRawBuffer(hsName, &cch);
        if (!p)
            return E_POINTER;
        m_rsName.Assign(p, (int)cch);
        return S_OK;
    }

    // ***IGraphicsEffectD2D1Interop***

    STDMETHODIMP GetSourceCount(UINT* pc) override
    {
        if (!pc)
            return E_POINTER;
        *pc = (UINT)m_vSource.size();
        return S_OK;
    }

    STDMETHODIMP GetSource(UINT idx, wge::IGraphicsEffectSource** ppSource) override
    {
        if (!ppSource)
            return E_POINTER;
        if (idx >= m_vSource.size())
        {
            *ppSource = nullptr;
            return E_BOUNDS;
        }
        const auto& p = m_vSource[idx];
        if (p)
            p->AddRef();
        *ppSource = p.Get();
        return S_OK;
    }

    STDMETHODIMP GetPropertyCount(UINT* pc) override
    {
        if (!pc)
            return E_POINTER;
        *pc = (UINT)m_vProp.size();
        return S_OK;
    }

    STDMETHODIMP GetProperty(UINT idx, IPropertyValue** ppValue) override
    {
        if (!ppValue)
            return E_POINTER;
        if (idx >= m_vProp.size())
        {
            *ppValue = nullptr;
            return E_BOUNDS;
        }
        const auto& p = m_vProp[idx];
        if (p)
            p->AddRef();
        *ppValue = p.Get();
        return S_OK;
    }

    //

    EckInlineNdCe auto& NameString() noexcept { return m_rsName; }
    EckInlineNdCe auto& NameString() const noexcept { return m_rsName; }

    void SetSourceCount(UINT c) noexcept { m_vSource.resize(c); }
    void SetSource(UINT idx, wge::IGraphicsEffectSource* pSource) noexcept
    {
        m_vSource[idx] = pSource;
    }

    void SetPropertyCount(UINT c) noexcept { m_vProp.resize(c); }
    void SetProperty(UINT idx, IPropertyValue* pSource) noexcept
    {
        m_vProp[idx] = pSource;
    }

    HRESULT SetProperty(
        _In_ ABI::Windows::Foundation::IPropertyValueStatics* pFactory,
        UINT idx,
        const auto& Value) noexcept
    {
        ComPtr<IPropertyValue> pValue;
        const auto hr = WgeMakePropertyValue(pValue.Self(), pFactory, Value);
        if (FAILED(hr))
            return hr;
        SetProperty(idx, pValue.Get());
        return S_OK;
    }
};

class CWge2DAffineTransform : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"InterpolationMode", D2D1_2DAFFINETRANSFORM_PROP_INTERPOLATION_MODE },
        { L"BorderMode",        D2D1_2DAFFINETRANSFORM_PROP_BORDER_MODE },
        { L"TransformMatrix",   D2D1_2DAFFINETRANSFORM_PROP_TRANSFORM_MATRIX },
        { L"Sharpness",         D2D1_2DAFFINETRANSFORM_PROP_SHARPNESS },
    };

    ECK_WGE_IMPL2(CLSID_D2D12DAffineTransform, Properties)
};

class CWgeAlphaMask : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 2;

    ECK_WGE_IMPL(CLSID_D2D1AlphaMask)
};

class CWgeArithmeticComposite : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 2;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"ClampOutput", D2D1_ARITHMETICCOMPOSITE_PROP_CLAMP_OUTPUT },
    };

    ECK_WGE_IMPL2(CLSID_D2D1ArithmeticComposite, Properties)
};

// NOTE DComposition不支持Dissolve、Hue、Saturation、Color、Luminosity
class CWgeBlend : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 2;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"Mode", D2D1_BLEND_PROP_MODE },
    };

    ECK_WGE_IMPL2(CLSID_D2D1Blend, Properties)
};

class CWgeBorder : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"ExtendX", D2D1_BORDER_PROP_EDGE_MODE_X },
        { L"ExtendY", D2D1_BORDER_PROP_EDGE_MODE_Y },
    };

    ECK_WGE_IMPL2(CLSID_D2D1Border, Properties)
};

class CWgeColorMatrix : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"ColorMatrix", D2D1_COLORMATRIX_PROP_COLOR_MATRIX },
        { L"AlphaMode",   D2D1_COLORMATRIX_PROP_ALPHA_MODE,   wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_COLORMATRIX_ALPHA_MODE },
        { L"ClampOutput", D2D1_COLORMATRIX_PROP_CLAMP_OUTPUT },
    };

    ECK_WGE_IMPL2(CLSID_D2D1ColorMatrix, Properties)
};

class CWgeComposite : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 2;// 可接受 2 个及以上输入
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"Mode", D2D1_COMPOSITE_PROP_MODE },
    };

    ECK_WGE_IMPL2(CLSID_D2D1Composite, Properties)
};

class CWgeContrast : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"Contrast",    D2D1_CONTRAST_PROP_CONTRAST },
        { L"ClampSource", D2D1_CONTRAST_PROP_CLAMP_INPUT },
    };

    ECK_WGE_IMPL2(CLSID_D2D1Contrast, Properties)
};

class CWgeCrossFade : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 2;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"CrossFade", D2D1_CROSSFADE_PROP_WEIGHT },
    };

    ECK_WGE_IMPL2(CLSID_D2D1CrossFade, Properties)
};

class CWgeDistantDiffuse : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"Azimuth",                    D2D1_DISTANTDIFFUSE_PROP_AZIMUTH,            wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_RADIANS_TO_DEGREES },
        { L"Elevation",                  D2D1_DISTANTDIFFUSE_PROP_ELEVATION,          wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_RADIANS_TO_DEGREES },
        { L"DiffuseAmount",              D2D1_DISTANTDIFFUSE_PROP_DIFFUSE_CONSTANT },
        { L"HeightMapScale",             D2D1_DISTANTDIFFUSE_PROP_SURFACE_SCALE },
        { L"LightColor",                 D2D1_DISTANTDIFFUSE_PROP_COLOR,              wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_COLOR_TO_VECTOR3 },
        { L"HeightMapKernelSize",        D2D1_DISTANTDIFFUSE_PROP_KERNEL_UNIT_LENGTH },
        { L"HeightMapInterpolationMode", D2D1_DISTANTDIFFUSE_PROP_SCALE_MODE },
        { L"LightColorHdr",              D2D1_DISTANTDIFFUSE_PROP_COLOR,              wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_UNKNOWN },
    };

    ECK_WGE_IMPL2(CLSID_D2D1DistantDiffuse, Properties)
};

class CWgeDistantSpecular : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"Azimuth",                    D2D1_DISTANTSPECULAR_PROP_AZIMUTH,            wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_RADIANS_TO_DEGREES },
        { L"Elevation",                  D2D1_DISTANTSPECULAR_PROP_ELEVATION,          wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_RADIANS_TO_DEGREES },
        { L"SpecularExponent",           D2D1_DISTANTSPECULAR_PROP_SPECULAR_EXPONENT },
        { L"SpecularAmount",             D2D1_DISTANTSPECULAR_PROP_SPECULAR_CONSTANT },
        { L"HeightMapScale",             D2D1_DISTANTSPECULAR_PROP_SURFACE_SCALE },
        { L"LightColor",                 D2D1_DISTANTSPECULAR_PROP_COLOR,              wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_COLOR_TO_VECTOR3 },
        { L"HeightMapKernelSize",        D2D1_DISTANTSPECULAR_PROP_KERNEL_UNIT_LENGTH },
        { L"HeightMapInterpolationMode", D2D1_DISTANTSPECULAR_PROP_SCALE_MODE },
        { L"LightColorHdr",              D2D1_DISTANTSPECULAR_PROP_COLOR,              wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_UNKNOWN },
    };

    ECK_WGE_IMPL2(CLSID_D2D1DistantSpecular, Properties)
};

class CWgeExposure : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"Exposure", D2D1_EXPOSURE_PROP_EXPOSURE_VALUE },
    };

    ECK_WGE_IMPL2(CLSID_D2D1Exposure, Properties)
};

class CWgeFlood : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 0;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"Color",    D2D1_FLOOD_PROP_COLOR, wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_COLOR_TO_VECTOR4 },
        { L"ColorHdr", D2D1_FLOOD_PROP_COLOR, wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_UNKNOWN },
    };

    ECK_WGE_IMPL2(CLSID_D2D1Flood, Properties)
};

class CWgeGammaTransfer : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"RedAmplitude",   D2D1_GAMMATRANSFER_PROP_RED_AMPLITUDE },
        { L"RedExponent",    D2D1_GAMMATRANSFER_PROP_RED_EXPONENT },
        { L"RedOffset",      D2D1_GAMMATRANSFER_PROP_RED_OFFSET },
        { L"RedDisable",     D2D1_GAMMATRANSFER_PROP_RED_DISABLE },
        { L"GreenAmplitude", D2D1_GAMMATRANSFER_PROP_GREEN_AMPLITUDE },
        { L"GreenExponent",  D2D1_GAMMATRANSFER_PROP_GREEN_EXPONENT },
        { L"GreenOffset",    D2D1_GAMMATRANSFER_PROP_GREEN_OFFSET },
        { L"GreenDisable",   D2D1_GAMMATRANSFER_PROP_GREEN_DISABLE },
        { L"BlueAmplitude",  D2D1_GAMMATRANSFER_PROP_BLUE_AMPLITUDE },
        { L"BlueExponent",   D2D1_GAMMATRANSFER_PROP_BLUE_EXPONENT },
        { L"BlueOffset",     D2D1_GAMMATRANSFER_PROP_BLUE_OFFSET },
        { L"BlueDisable",    D2D1_GAMMATRANSFER_PROP_BLUE_DISABLE },
        { L"AlphaAmplitude", D2D1_GAMMATRANSFER_PROP_ALPHA_AMPLITUDE },
        { L"AlphaExponent",  D2D1_GAMMATRANSFER_PROP_ALPHA_EXPONENT },
        { L"AlphaOffset",    D2D1_GAMMATRANSFER_PROP_ALPHA_OFFSET },
        { L"AlphaDisable",   D2D1_GAMMATRANSFER_PROP_ALPHA_DISABLE },
        { L"ClampOutput",    D2D1_GAMMATRANSFER_PROP_CLAMP_OUTPUT },
    };

    ECK_WGE_IMPL2(CLSID_D2D1GammaTransfer, Properties)
};

class CWgeGaussianBlur : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"BlurAmount",   D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION },
        { L"Optimization", D2D1_GAUSSIANBLUR_PROP_OPTIMIZATION },
        { L"BorderMode",   D2D1_GAUSSIANBLUR_PROP_BORDER_MODE },
    };

    ECK_WGE_IMPL2(CLSID_D2D1GaussianBlur, Properties)
};

class CWgeGrayscale : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;

    ECK_WGE_IMPL(CLSID_D2D1Grayscale)
};

class CWgeHueRotation : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"Angle", D2D1_HUEROTATION_PROP_ANGLE, wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_RADIANS_TO_DEGREES },
    };

    ECK_WGE_IMPL2(CLSID_D2D1HueRotation, Properties)
};

class CWgeInvert : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;

    ECK_WGE_IMPL(CLSID_D2D1Invert)
};

class CWgeLuminanceToAlpha : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;

    ECK_WGE_IMPL(CLSID_D2D1LuminanceToAlpha)
};

class CWgeOpacity : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"Opacity", D2D1_OPACITY_PROP_OPACITY },
    };

    ECK_WGE_IMPL2(CLSID_D2D1Opacity, Properties)
};

class CWgePointDiffuse : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"LightPosition",              D2D1_POINTDIFFUSE_PROP_LIGHT_POSITION },
        { L"DiffuseAmount",              D2D1_POINTDIFFUSE_PROP_DIFFUSE_CONSTANT },
        { L"HeightMapScale",             D2D1_POINTDIFFUSE_PROP_SURFACE_SCALE },
        { L"LightColor",                 D2D1_POINTDIFFUSE_PROP_COLOR,              wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_COLOR_TO_VECTOR3 },
        { L"HeightMapKernelSize",        D2D1_POINTDIFFUSE_PROP_KERNEL_UNIT_LENGTH },
        { L"HeightMapInterpolationMode", D2D1_POINTDIFFUSE_PROP_SCALE_MODE },
        { L"LightColorHdr",              D2D1_POINTDIFFUSE_PROP_COLOR,              wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_UNKNOWN },
    };

    ECK_WGE_IMPL2(CLSID_D2D1PointDiffuse, Properties)
};

class CWgePointSpecular : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"LightPosition",              D2D1_POINTSPECULAR_PROP_LIGHT_POSITION },
        { L"SpecularExponent",           D2D1_POINTSPECULAR_PROP_SPECULAR_EXPONENT },
        { L"SpecularAmount",             D2D1_POINTSPECULAR_PROP_SPECULAR_CONSTANT },
        { L"HeightMapScale",             D2D1_POINTSPECULAR_PROP_SURFACE_SCALE },
        { L"LightColor",                 D2D1_POINTSPECULAR_PROP_COLOR,              wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_COLOR_TO_VECTOR3 },
        { L"HeightMapKernelSize",        D2D1_POINTSPECULAR_PROP_KERNEL_UNIT_LENGTH },
        { L"HeightMapInterpolationMode", D2D1_POINTSPECULAR_PROP_SCALE_MODE },
        { L"LightColorHdr",              D2D1_POINTSPECULAR_PROP_COLOR,              wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_UNKNOWN },
    };

    ECK_WGE_IMPL2(CLSID_D2D1PointSpecular, Properties)
};

class CWgeSaturation : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"Saturation", D2D1_SATURATION_PROP_SATURATION },
    };

    ECK_WGE_IMPL2(CLSID_D2D1Saturation, Properties)
};

class CWgeSepia : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"Intensity", D2D1_SEPIA_PROP_INTENSITY },
        { L"AlphaMode", D2D1_SEPIA_PROP_ALPHA_MODE, wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_COLORMATRIX_ALPHA_MODE },
    };

    ECK_WGE_IMPL2(CLSID_D2D1Sepia, Properties)
};

class CWgeSpotDiffuse : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"LightPosition",              D2D1_SPOTDIFFUSE_PROP_LIGHT_POSITION },
        { L"LightTarget",                D2D1_SPOTDIFFUSE_PROP_POINTS_AT },
        { L"Focus",                      D2D1_SPOTDIFFUSE_PROP_FOCUS },
        { L"LimitingConeAngle",          D2D1_SPOTDIFFUSE_PROP_LIMITING_CONE_ANGLE, wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_RADIANS_TO_DEGREES },
        { L"DiffuseAmount",              D2D1_SPOTDIFFUSE_PROP_DIFFUSE_CONSTANT },
        { L"HeightMapScale",             D2D1_SPOTDIFFUSE_PROP_SURFACE_SCALE },
        { L"LightColor",                 D2D1_SPOTDIFFUSE_PROP_COLOR,              wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_COLOR_TO_VECTOR3 },
        { L"HeightMapKernelSize",        D2D1_SPOTDIFFUSE_PROP_KERNEL_UNIT_LENGTH },
        { L"HeightMapInterpolationMode", D2D1_SPOTDIFFUSE_PROP_SCALE_MODE },
        { L"LightColorHdr",              D2D1_SPOTDIFFUSE_PROP_COLOR,              wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_UNKNOWN },
    };

    ECK_WGE_IMPL2(CLSID_D2D1SpotDiffuse, Properties)
};

class CWgeSpotSpecular : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"LightPosition",              D2D1_SPOTSPECULAR_PROP_LIGHT_POSITION },
        { L"LightTarget",                D2D1_SPOTSPECULAR_PROP_POINTS_AT },
        { L"Focus",                      D2D1_SPOTSPECULAR_PROP_FOCUS },
        { L"LimitingConeAngle",          D2D1_SPOTSPECULAR_PROP_LIMITING_CONE_ANGLE, wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_RADIANS_TO_DEGREES },
        { L"SpecularExponent",           D2D1_SPOTSPECULAR_PROP_SPECULAR_EXPONENT },
        { L"SpecularAmount",             D2D1_SPOTSPECULAR_PROP_SPECULAR_CONSTANT },
        { L"HeightMapScale",             D2D1_SPOTSPECULAR_PROP_SURFACE_SCALE },
        { L"LightColor",                 D2D1_SPOTSPECULAR_PROP_COLOR,              wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_COLOR_TO_VECTOR3 },
        { L"HeightMapKernelSize",        D2D1_SPOTSPECULAR_PROP_KERNEL_UNIT_LENGTH },
        { L"HeightMapInterpolationMode", D2D1_SPOTSPECULAR_PROP_SCALE_MODE },
        { L"LightColorHdr",              D2D1_SPOTSPECULAR_PROP_COLOR,              wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_UNKNOWN },
    };

    ECK_WGE_IMPL2(CLSID_D2D1SpotSpecular, Properties)
};

class CWgeTemperatureAndTint : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"Temperature", D2D1_TEMPERATUREANDTINT_PROP_TEMPERATURE },
        { L"Tint",        D2D1_TEMPERATUREANDTINT_PROP_TINT },
    };

    ECK_WGE_IMPL2(CLSID_D2D1TemperatureTint, Properties)
};

class CWgeTint : public CWgeEffectBase
{
public:
    static constexpr UINT SourceCount = 1;
    static constexpr WGE_FX_PROPERTY_MAPPING Properties[]
    {
        { L"Color",       D2D1_TINT_PROP_COLOR,        wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_COLOR_TO_VECTOR4 },
        { L"ClampOutput", D2D1_TINT_PROP_CLAMP_OUTPUT },
        { L"ColorHdr",    D2D1_TINT_PROP_COLOR,        wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_UNKNOWN },
    };

    ECK_WGE_IMPL2(CLSID_D2D1Tint, Properties)
};
ECK_NAMESPACE_END