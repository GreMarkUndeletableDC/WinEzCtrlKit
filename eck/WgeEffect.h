#pragma once
#include "CString.h"
#include "ComPtr.h"
#include "CUnknown.h"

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
        std::is_same_v<T, D2D1::Matrix5x4F>
        )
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
        if (pclsid)                         \
        {                                   \
            *pclsid = Clsid;                \
            return S_OK;                    \
        }                                   \
        return E_POINTER;                   \
    }

struct WGE_FX_PROPERTY_MAPPING
{
    PCWSTR pszName;
    UINT idx;
    wge::GRAPHICS_EFFECT_PROPERTY_MAPPING eMapping;
};

// 实现IGraphicsEffectD2D1Interop::GetNamedPropertyMapping
// 必须为将进行动画处理的属性设置映射关系
#define ECK_WGE_IMPL_PROPMAPPING(MappingArray)            \
    STDMETHODIMP GetNamedPropertyMapping(                 \
        PCWSTR pszName,                                   \
        UINT* pidx,                                       \
        wge::GRAPHICS_EFFECT_PROPERTY_MAPPING* peMapping) \
    {                                                     \
        if (!pszName)                                     \
            return E_POINTER;                             \
        for (const auto& e : MappingArray)                \
        {                                                 \
            if (TcsEqualI(pszName, e.pszName))            \
            {                                             \
                if (pidx)                                 \
                    *pidx = e.idx;                        \
                if (peMapping)                            \
                    *peMapping = e.eMapping;              \
                return S_OK;                              \
            }                                             \
        }                                                 \
        return E_FAIL;                                    \
    }

// 实现IGraphicsEffectD2D1Interop::GetNamedPropertyMapping为E_NOTIMPL
#define ECK_WGE_IMPL_NO_PROPMAPPING()                     \
    STDMETHODIMP GetNamedPropertyMapping(                 \
        PCWSTR, UINT* pu,                                 \
        wge::GRAPHICS_EFFECT_PROPERTY_MAPPING* pe)        \
    {                                                     \
        if (pu) *pu = UINT_MAX;                           \
        if (pe) *pe = wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_UNKNOWN;  \
        return E_NOTIMPL;                                 \
    }

#define ECK_WGE_IMPL(Clsid)                     \
    ECK_WGE_IMPL_CLSID(Clsid)                   \
    ECK_WGE_IMPL_NO_PROPMAPPING()

#define ECK_WGE_IMPL2(Clsid, MappingArray)      \
    ECK_WGE_IMPL_CLSID(Clsid)                   \
    ECK_WGE_IMPL_PROPMAPPING(MappingArray)

class CWgeEffectBase : public CUnknown<CWgeEffectBase,
    wge::IGraphicsEffect,
    wge::IGraphicsEffectSource,
    wge::IGraphicsEffectD2D1Interop>
{
private:
    struct SOURCE
    {
        UINT idx{};
        ComPtr<wge::IGraphicsEffectSource> pSource{};

        constexpr std::strong_ordering operator<=>(const SOURCE& x) const noexcept
        {
            return idx <=> x.idx;
        }
    };

    struct PROPERTY
    {
        UINT idx{};
        ComPtr<ABI::Windows::Foundation::IPropertyValue> pValue{};

        constexpr std::strong_ordering operator<=>(const PROPERTY& x) const noexcept
        {
            return idx <=> x.idx;
        }
    };

    CStringW m_rsName{};
    std::vector<SOURCE> m_vSource{};// 从小到大排序
    std::vector<PROPERTY> m_vProp{};// 从小到大排序
public:
    virtual ~CWgeEffectBase() = default;

    // ***IGraphicsEffect***

    STDMETHODIMP get_Name(HSTRING* phstName) override
    {
        return WindowsCreateString(m_rsName.Data(), m_rsName.Size(), phstName);
    }

    STDMETHODIMP put_Name(HSTRING hstName) override
    {
        UINT32 cch;
        const auto pBuf = WindowsGetStringRawBuffer(hstName, &cch);
        m_rsName.Assign(pBuf, (int)cch);
        return S_OK;
    }

    // ***IGraphicsEffectD2D1Interop***

    STDMETHODIMP GetSourceCount(UINT* pc) override
    {
        if (pc)
        {
            *pc = (UINT)m_vSource.size();
            return S_OK;
        }
        return E_POINTER;
    }

    STDMETHODIMP GetSource(UINT idx, wge::IGraphicsEffectSource** ppSource) override
    {
        if (!ppSource)
            return E_POINTER;
        const auto it = std::lower_bound(
            m_vSource.begin(), m_vSource.end(), SOURCE{ idx });
        if (it != m_vSource.end() && it->idx == idx)
        {
            *ppSource = it->pSource.Get();
            (*ppSource)->AddRef();
            return S_OK;
        }
        *ppSource = nullptr;
        return E_FAIL;
    }

    STDMETHODIMP GetPropertyCount(UINT* pc) override
    {
        if (pc)
        {
            *pc = (UINT)m_vProp.size();
            return S_OK;
        }
        return E_POINTER;
    }

    STDMETHODIMP GetProperty(UINT idx,
        ABI::Windows::Foundation::IPropertyValue** ppValue) override
    {
        if (!ppValue)
            return E_POINTER;
        const auto it = std::lower_bound(
            m_vProp.begin(), m_vProp.end(), PROPERTY{ idx });
        if (it != m_vProp.end() && it->idx == idx)
        {
            *ppValue = it->pValue.Get();
            (*ppValue)->AddRef();
            return S_OK;
        }
        *ppValue = nullptr;
        return E_FAIL;
    }

    //

    EckInlineNdCe auto& NameString() noexcept { return m_rsName; }
    EckInlineNdCe auto& NameString() const noexcept { return m_rsName; }

    HRESULT SetInput(
        UINT idx,
        wge::IGraphicsEffectSource* pSource) noexcept
    {
        if (!pSource)
            return E_POINTER;
        const auto it = std::lower_bound(
            m_vSource.begin(), m_vSource.end(), SOURCE{ idx });

        if (it == m_vSource.end())
            m_vSource.emplace_back(idx, pSource);
        else if (it->idx != idx)
            m_vSource.emplace(it, idx, pSource);
        else
            it->pSource = pSource;
        return S_OK;
    }

    HRESULT SetValue(
        UINT idx,
        ABI::Windows::Foundation::IPropertyValue* pValue) noexcept
    {
        if (!pValue)
            return E_POINTER;
        const auto it = std::lower_bound(
            m_vProp.begin(), m_vProp.end(), PROPERTY{ idx });

        if (it == m_vProp.end())
            m_vProp.emplace_back(idx, pValue);
        else if (it->idx != idx)
            m_vProp.emplace(it, idx, pValue);
        else
            it->pValue = pValue;
        return S_OK;
    }
};

class CWgeGaussianBlur : public CWgeEffectBase
{
private:
    static constexpr WGE_FX_PROPERTY_MAPPING Mapping[]
    {
        {
            L"Deviation",
            D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION,
            wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_DIRECT
        }
    };
public:
    ECK_WGE_IMPL2(CLSID_D2D1GaussianBlur, Mapping)
};

class CWgeBorder : public CWgeEffectBase
{
public:
    ECK_WGE_IMPL(CLSID_D2D1Border)
};

class CWgeOpacity : public CWgeEffectBase
{
private:
    static constexpr WGE_FX_PROPERTY_MAPPING Mapping[]
    {
        {
            L"Opacity",
            D2D1_OPACITY_PROP_OPACITY,
            wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_DIRECT
        }
    };
public:
    ECK_WGE_IMPL2(CLSID_D2D1Opacity, Mapping)
};

class CWgeBlend : public CWgeEffectBase
{
public:
    ECK_WGE_IMPL(CLSID_D2D1Blend)
};

class CWgeFlood : public CWgeEffectBase
{
private:
    static constexpr WGE_FX_PROPERTY_MAPPING Mapping[]
    {
        {
            L"Color",
            D2D1_FLOOD_PROP_COLOR,
            wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_DIRECT
        }
    };
public:
    ECK_WGE_IMPL2(CLSID_D2D1Flood, Mapping)
};

class CWgeSaturation : public CWgeEffectBase
{
private:
    static constexpr WGE_FX_PROPERTY_MAPPING Mapping[]
    {
        {
            L"Saturation",
            D2D1_SATURATION_PROP_SATURATION,
            wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_DIRECT
        }
    };
public:
    ECK_WGE_IMPL2(CLSID_D2D1Saturation, Mapping)
};

class CWgeComposite : public CWgeEffectBase
{
public:
    ECK_WGE_IMPL(CLSID_D2D1Composite)
};

class CWgeColorMatrix : public CWgeEffectBase
{
public:
    ECK_WGE_IMPL(CLSID_D2D1ColorMatrix)
};

class CWgeTint : public CWgeEffectBase
{
private:
    static constexpr WGE_FX_PROPERTY_MAPPING Mapping[]
    {
        {
            L"Color",
            D2D1_TINT_PROP_COLOR,
            wge::GRAPHICS_EFFECT_PROPERTY_MAPPING_DIRECT
        }
    };
public:
    ECK_WGE_IMPL2(CLSID_D2D1Tint, Mapping)
};
ECK_NAMESPACE_END