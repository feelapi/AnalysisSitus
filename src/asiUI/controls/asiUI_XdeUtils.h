//-----------------------------------------------------------------------------
// Created on: 08 August 2026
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

#ifndef asiUI_XdeUtils_h
#define asiUI_XdeUtils_h

// asiUI includes
#include <asiUI_CommonFacilities.h>

// asiAlgo includes
#include <asiAlgo_Naming.h>

// OCCT includes
#include <TopoDS_Shape.hxx>

//-----------------------------------------------------------------------------

//! Operations shared by the widgets which browse an XDE document.
//!
//! These live outside the widgets because the same command is offered from
//! several panes at once -- the scene tree, the parts list and the 3D view --
//! and each of them arrives at the shape by its own route.
namespace asiUI_XdeUtils
{
  //! Makes the passed shape the active part of the Data Model and actualizes
  //! the part viewer.
  //!
  //! The camera is left where it is: activating a part is normally done while
  //! stepping through an assembly, and refitting on every step would keep
  //! throwing away the viewpoint the user has set up.
  //!
  //! \param[in] cf     common facilities carrying the Model and the viewer.
  //! \param[in] shape  shape to become the active part.
  //! \param[in] naming naming service to attach, if any. Pass a null handle
  //!                   for a shape which is not a single part prototype: the
  //!                   names refer to subshapes of one particular prototype
  //!                   and mean nothing for a compound of several, or for a
  //!                   located copy.
  //! \return true if the part has been set, false if the input was unusable.
  asiUI_EXPORT bool
    SetActivePart(const Handle(asiUI_CommonFacilities)& cf,
                  const TopoDS_Shape&                   shape,
                  const Handle(asiAlgo_Naming)&         naming = nullptr);
}

#endif
