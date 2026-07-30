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

// Own include
#include <asiVisuAsm_PartPrs.h>

// OCCT includes
#include <Prs3d_Drawer.hxx>
#include <Prs3d_LineAspect.hxx>

//-----------------------------------------------------------------------------

asiVisuAsm_PartPrs::asiVisuAsm_PartPrs(const TopoDS_Shape& shape,
                                       const TDF_Label&    label)
: AIS_ColoredShape (shape),
  m_label          (label)
{
  // Draw face boundaries: without them a shaded assembly reads as a blob.
  const Handle(Prs3d_Drawer)& drawer = this->Attributes();
  //
  drawer->SetFaceBoundaryDraw(true);
  drawer->SetFaceBoundaryAspect( new Prs3d_LineAspect(Quantity_NOC_BLACK, Aspect_TOL_SOLID, 1.0) );

  // The prototype is never displayed on its own, so the deflection has to be
  // computed against its own bounding box rather than against the (much
  // larger) bounding box of the whole assembly. Relative deflection would
  // otherwise produce visibly different quality for parts of different size.
  this->SetOwnDeviationCoefficient(1.0e-3);
}
