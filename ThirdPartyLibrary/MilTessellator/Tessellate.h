// Licensed to the .NET Foundation under one or more agreements.
// The .NET Foundation licenses this file to you under the MIT license.
// See the LICENSE file in the project root for more information.

#pragma once

#include "Scanner.h"

ECK_MIL_TESS_NAMESPACE_BEGIN

//+-----------------------------------------------------------------------------
//

//
//  $TAG ENGR

//      $Module:    win_mil_graphics_geometry
//      $Keywords:
//
//  $Description:
//      Tessellate a shape
//
//  $ENDTAG
//
//  Classes:
//      CTessellator, CVertexRef, CVertexRefPool
//
//------------------------------------------------------------------------------

#define VALIDATE_BANDS

//+-----------------------------------------------------------------------------
//
//  Class:
//      CTessellator
//
//  Synopsis:
//      Tessellates the fill bands defined by a list of chains
//
//  Notes:
//
//------------------------------------------------------------------------------


class CTessellator : public CScanner
{

protected:

    // Helper classes

    class CVertexRefPool;

    //+-------------------------------------------------------------------------
    //
    //  Class:
    //      CVertexRef
    //
    //  Synopsis:
    //      A Vertex reference in a doubly linked list
    //
    //  Notes:
    //
    //--------------------------------------------------------------------------
    class CVertexRef
    {
    public:

        void Initialize(
            const GpPointR& point,   // The vertex to initialize to
            VertexId wIndex);             // Trianguation vertex index

        void operator = (
            const CVertexRef& other);   // The other object to copy

        CVertexRef* GetLeft() const
        {
            return m_pLeft;
        }

        CVertexRef* GetRight() const
        {
            return m_pRight;
        }

        const VertexId& Index() const
        {
            return m_wIndex;
        }

        VertexId HasIndex() const
        {
            return (m_wIndex != InvalidVertexId);
        }

        void SetAsLeftmost()
        {
            m_pLeft = nullptr;
        }

        void SetAsRightmost()
        {
            m_pRight = nullptr;
        }

        const GpPointR& GetPoint() const
        {
            return m_point;
        }

        bool IsLowerThan(const CVertexRef* pOther) const
        {
            return AreAscending(GetPoint(), pOther->GetPoint());
        }

        void LinkTo(
            CVertexRef* pRight);
        // The vertex on the right to link to (nullptr OK)

        CVertexRef* Split(
            CVertexRefPool& mem); // The memory pool to allocate from


    protected:
        GpPointR         m_point;   // Canonical workspace point for this ID
        VertexId            m_wIndex;    // Vertex index in the triangle buffer
        CVertexRef* m_pLeft;    // Link to vertex on the left
        CVertexRef* m_pRight;   // Link to vertex on the right
    };

    //+-------------------------------------------------------------------------
    //
    //  Class:
    //      CVertexRefPool
    //
    //  Synopsis:
    //      A memory pool for vertices
    //
    //  Notes:
    //      I am setting this up as a class to support type-checking when passed
    //      as an argument.
    //
    //--------------------------------------------------------------------------
    class CVertexRefPool : public TMemBlockBase<CVertexRef>
    {
    public:
        constexpr explicit CVertexRefPool(Kw::ITessellationHost* pHost) noexcept
            : TMemBlockBase<CVertexRef>(pHost)
        {
        }

        virtual ~CVertexRefPool()
        {
        }

        CVertexRef* AllocateVertexRef(
            const GpPointR& point,
            // Vertex to reference
            VertexId wIndex);
        // Trianguation vertex index

    };  // End of definition of CVertexRefPool
    //----------------------------------------------------------------------------------------------

    //                  CTessellator members

public:
    CTessellator(
        Kw::ITessellationHost* pHost,
        GeometrySink& sink)
        : CScanner(pHost),
        m_refSink(sink),
        m_oMem(pHost)
    {
    }

    virtual ~CTessellator()
    {
    }

public:

    // Inline methods
    void SetCeiling(
        CChain* pChain,
        // The chain to attach the ceiling to
        CVertexRef* pCeiling)
        // The ceiling end
    {
        Assert(pChain);
        pChain->SetTaskData(pCeiling);
    }

    CVertexRef* GetCeiling(
        CChain* pChain)
        // The chain to get the ceiling from
    {
        return static_cast<CVertexRef*>(pChain->GetTaskData());
    }

    // CScanner overrides
    virtual HRESULT ProcessTheJunction();

    virtual HRESULT ProcessCurrentVertex(
        CChain* pChain);
    // The chain whose current vertex we're processing

// Methods supporting these overrides
    HRESULT CreateBands(
        CChain* pFirst,
        // The first left chain
        const CChain* pLast,
        // The last right chain
        VertexId wIndex);
    // Trianguation index of the common head vertex

    HRESULT ProcessAllTails(
        VertexId    wIndex,
        // Trianguation index of the common tail vertex
        CChain* pLeftmost,
        // The leftmost tail
        const CChain* pRightmost);
    // The rightmost tail

    HRESULT MergeTheBands(
        CChain* pLeftmostTail,
        // The leftmost tail
        CChain* pRightmostTail);
    // The rightmost tail

    HRESULT SplitTheBand(
        CChain* pLeftmostHead,
        // The leftmost head
        CChain* pRightmostHead,
        // The rightmost head
        VertexId    wIndex);
    // Trianguation index of the current junction vertex

    HRESULT Connect(
        CChain* pChain,
        // A chain, to which a vertex is added here
        CVertexRef* pCeiling,
        // Ceiling end vertex
        VertexId        wIndex);
    // Trianguation index of the current junction vertex

    HRESULT ProcessAsRight(
        CChain* pChain,
        // The chain to process
        CVertexRef* pNext);
    // Reference to the next vertex down the chain

    HRESULT ProcessAsLeft(
        CChain* pChain,
        // The chain to process
        CVertexRef* pNext);
    // Reference to the next vertex down the chain

    MIL_FORCEINLINE HRESULT AddVertex(
        const GpPointR& ptR,
        // The vertex location
        VertexId& wIndex);
    // Triangulation vertex index

    MIL_FORCEINLINE HRESULT CreateTriangle(
        const CVertexRef& vr1,
        // First vertex
        const CVertexRef& vr2,
        // Second vertex
        const CVertexRef& vr3)
        // Third vertex
    {
        return m_refSink.AddTriangle(vr1.Index(), vr2.Index(), vr3.Index());
    }


    // Debug

// Data
private:
    GeometrySink& m_refSink;         // Geometry recipient
    CVertexRefPool  m_oMem;             // Memory pool for ceiling vertices
};

ECK_MIL_TESS_NAMESPACE_END
