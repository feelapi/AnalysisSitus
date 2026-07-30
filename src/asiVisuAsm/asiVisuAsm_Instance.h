//-----------------------------------------------------------------------------
// Created on: 30 July 2026
//-----------------------------------------------------------------------------
// Copyright (c) 2026-present, Sergey Slyadnev
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
//    * Redistributions of source code must retain the above copyright
//      notice, this list of conditions and the following disclaimer.
//    * Redistributions in binary form must reproduce the above copyright
//      notice, this list of conditions and the following disclaimer in the
//      documentation and/or other materials provided with the distribution.
//    * Neither the name of the copyright holder(s) nor the
//      names of all contributors may be used to endorse or promote products
//      derived from this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
// ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
// WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
// DISCLAIMED. IN NO EVENT SHALL THE AUTHORS OR CONTRIBUTORS BE LIABLE FOR ANY
// DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
// (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
// LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
// ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
// SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
//-----------------------------------------------------------------------------

#ifndef asiVisuAsm_Instance_h
#define asiVisuAsm_Instance_h

// asiVisuAsm includes
#include <asiVisuAsm.h>

// asiAsm includes
#include <asiAsm_XdePersistentIds.h>

// OCCT includes
#include <AIS_ConnectedInteractive.hxx>
#include <TDF_Label.hxx>

//-----------------------------------------------------------------------------

//! \ingroup ASIVISUASM
//!
//! Presentation of a single *occurrence* (assembly item) of a part.
//!
//! This object owns no geometry. It references an asiVisuAsm_PartPrs built for
//! the corresponding prototype and adds a local transformation. Colour,
//! transparency, visibility, display mode and highlighting are properties of
//! this object, hence they are per-occurrence.
//!
//! The assembly item ID is carried twice on purpose:
//!  - as a typed member, for the API of this module;
//!  - as the AIS owner (a TCollection_HAsciiString), so that a bare
//!    AIS_InteractiveObject picked from the context can be traced back to the
//!    assembly item without knowing this class.
//!
//! No selection logic is overridden here. Since OCCT 7.6 the base class
//! implements per-instance sub-shape selection itself
//! (AIS_ConnectedInteractive::computeSubShapeSelection), cloning the
//! prototype's sensitive entities and re-owning them for this instance, so
//! face/edge picking inside one occurrence does not light up its siblings.
class asiVisuAsm_Instance : public AIS_ConnectedInteractive
{
public:

  // OCCT RTTI
  DEFINE_STANDARD_RTTI_INLINE(asiVisuAsm_Instance, AIS_ConnectedInteractive)

public:

  //! Ctor.
  //! \param[in] item       assembly item ID (the occurrence path).
  //! \param[in] protoLabel OCAF label of the referenced prototype.
  asiVisuAsm_EXPORT
    asiVisuAsm_Instance(const asiAsm::xde::AssemblyItemId& item,
                        const TDF_Label&                   protoLabel);

public:

  //! \return the represented assembly item.
  const asiAsm::xde::AssemblyItemId& GetItem() const
  {
    return m_item;
  }

  //! \return OCAF label of the referenced prototype.
  const TDF_Label& GetPrototypeLabel() const
  {
    return m_protoLabel;
  }

public:

  //! Extracts the assembly item ID from an arbitrary interactive object, if
  //! that object happens to be an instance of this class.
  //! \param[in]  io   interactive object to check.
  //! \param[out] item extracted assembly item ID.
  //! \return true if the ID was extracted, false -- otherwise.
  asiVisuAsm_EXPORT static bool
    GetItem(const Handle(AIS_InteractiveObject)& io,
            asiAsm::xde::AssemblyItemId&         item);

private:

  asiAsm::xde::AssemblyItemId m_item;       //!< Represented occurrence.
  TDF_Label                   m_protoLabel; //!< Label of the prototype.

};

#endif
