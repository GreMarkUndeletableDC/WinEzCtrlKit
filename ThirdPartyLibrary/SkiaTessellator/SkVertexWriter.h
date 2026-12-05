/*
 * Minimal stand-in for Skia's skgpu::VertexWriter, used by the ported tessellator.
 *
 * The upstream tessellator streams non-indexed vertices (position [, coverage]) through
 * this type. The Eck port forwards every finished vertex to the ITessellationHost and
 * assembles one indexed triangle for each group of three streamed vertices, which is the
 * only pattern the triangulators use.
 */
#pragma once

#include "EckSkia.h"
#include "SkPoint.h"

namespace skgpu
{
    class VertexWriter
    {
    public:
        VertexWriter() = default;
        VertexWriter(eck::Kw::ITessellationHost* pHost, bool bEmitCoverage) noexcept
            : fHost{ pHost }, fEmitCoverage{ bEmitCoverage }
        {
        }

        explicit operator bool() const noexcept { return fHost != nullptr; }

        VertexWriter& operator<<(const eck::Detail::SkiaTessellator::SkPoint& pt) noexcept
        {
            fX = pt.fX;
            fY = pt.fY;
            if (!fEmitCoverage)
                this->FlushVertex(1.f);
            return *this;
        }

        VertexWriter& operator<<(float fCoverage) noexcept
        {
            if (fEmitCoverage)
                this->FlushVertex(fCoverage);
            return *this;
        }

        // BufferWriter-compatible mark, kept so adapted call sites stay close to upstream.
        struct Mark
        {
            unsigned fVertexCount;
            Mark operator-(const Mark& m) const noexcept
            {
                return Mark{ fVertexCount - m.fVertexCount };
            }
            unsigned operator/(unsigned uStride) const noexcept
            {
                return fVertexCount / uStride;
            }
        };
        Mark mark() const noexcept { return Mark{ fVertexCount }; }

    private:
        void FlushVertex(float fCoverage) noexcept
        {
            const UINT index = fHost->TslGetVertexCount();
            fHost->TslAppendVertex(fX, fY, fCoverage);
            fTriangle[fTriangleCount++] = index;
            ++fVertexCount;
            if (fTriangleCount == 3)
            {
                fHost->TslAppendTriangle(fTriangle[0], fTriangle[1], fTriangle[2]);
                fTriangleCount = 0;
            }
        }

        eck::Kw::ITessellationHost* fHost{};
        bool fEmitCoverage{};
        float fX{}, fY{};
        unsigned fVertexCount{};
        UINT fTriangle[3]{};
        unsigned fTriangleCount{};
    };
}
