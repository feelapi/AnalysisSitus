//-----------------------------------------------------------------------------
// Created on: 19 April 2018
//-----------------------------------------------------------------------------
// Copyright (c) 2018, Sergey Slyadnev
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
#include <asiVisu_TolerantRangePrs.h>

// asiVisu includes
#include <asiVisu_LabelsPipeline.h>
#include <asiVisu_MeshDataProvider.h>
#include <asiVisu_MeshPipeline.h>
#include <asiVisu_ShapeDataProvider.h>
#include <asiVisu_ShapePipeline.h>
#include <asiVisu_TolerantLabelsDataProvider.h>

// VTK includes
#pragma warning(push, 0)
#include <vtkMapper.h>
#include <vtkProperty.h>
#pragma warning(pop)

//! Creates a Presentation object for the passed Node.
//! \param[in] N Node to create a Presentation for.
asiVisu_TolerantRangePrs::asiVisu_TolerantRangePrs(const Handle(ActAPI_INode)& N)
: asiVisu_DefaultPrs(N)
{
  // Create Data Provider.
  Handle(asiVisu_ShapeDataProvider)
    DP = new asiVisu_ShapeDataProvider( N->GetId(),
                                        ActParamStream() << N->Parameter(asiData_TolerantRangeNode::PID_Shape) );

  // Main pipeline.
  Handle(asiVisu_ShapePipeline) pl = new asiVisu_ShapePipeline(false);
  //
  pl->GetDisplayModeFilter()->SetDisplayMode(ShapeDisplayMode_ShadedAndWireframe);

  // Pipeline for contours.
  this->addPipeline        ( Pipeline_Main, pl );
  this->assignDataProvider ( Pipeline_Main, DP );

  // Configure.
  pl->Actor()->GetProperty()->SetPointSize(5.0f);

  // Get color.
  Handle(asiData_TolerantRangeNode)
    rangeNode = Handle(asiData_TolerantRangeNode)::DownCast(N);
  //
  const int colorNum = rangeNode->GetColor();

  // Convert color to QColor.
  ActAPI_Color color = ActAPI_Color::IntToColor(colorNum);

  // Set color for the main actor.
  pl->Actor()->GetProperty()->SetColor( color.Red(), color.Green(), color.Blue() );

  /* Pipeline for the tolerance envelopes. */

  Handle(asiVisu_MeshDataProvider)
    envelopeDP = new asiVisu_MeshDataProvider( N->GetId(),
                                               Handle(ActData_MeshParameter)::DownCast( N->Parameter(asiData_TolerantRangeNode::PID_Envelope) ),
                                               Handle(ActData_IntParameter)::DownCast( N->Parameter(asiData_TolerantRangeNode::PID_Color) ),
                                               Handle(ActData_IntParameter)::DownCast( N->Parameter(asiData_TolerantRangeNode::PID_Color) ) );

  Handle(asiVisu_MeshPipeline) envelopePl = new asiVisu_MeshPipeline();
  //
  this->addPipeline        ( Pipeline_Envelope, envelopePl );
  this->assignDataProvider ( Pipeline_Envelope, envelopeDP );

  // The envelopes share the color of the range they belong to.
  envelopePl->Actor()->GetProperty()->SetColor( color.Red(), color.Green(), color.Blue() );

  /* Pipeline for the labels reporting the tolerance values. */

  Handle(asiVisu_TolerantLabelsDataProvider)
    labelsDP = new asiVisu_TolerantLabelsDataProvider(rangeNode);

  this->addPipeline        ( Pipeline_Labels, new asiVisu_LabelsPipeline );
  this->assignDataProvider ( Pipeline_Labels, labelsDP );
}

//! Shows/hides the labels annotating the tolerance envelopes.
//! \param[in] on true to show the labels, false to hide them.
void asiVisu_TolerantRangePrs::SetLabelsVisible(const bool on) const
{
  Handle(asiVisu_LabelsPipeline)
    pl = Handle(asiVisu_LabelsPipeline)::DownCast( this->GetPipeline(Pipeline_Labels) );
  //
  if ( pl.IsNull() )
    return;

  // The text is drawn by the dedicated 2D actor of the pipeline. The actor of
  // the pipeline itself carries the anchor points only, so switching that one
  // alone would have no visible effect whatsoever.
  pl->GetLabelActor()->SetVisibility(on ? 1 : 0);
  pl->Actor()        ->SetVisibility(on ? 1 : 0);
}

//! \return true if the labels annotating the envelopes are visible.
bool asiVisu_TolerantRangePrs::AreLabelsVisible() const
{
  Handle(asiVisu_LabelsPipeline)
    pl = Handle(asiVisu_LabelsPipeline)::DownCast( this->GetPipeline(Pipeline_Labels) );
  //
  return pl.IsNull() ? false : ( pl->GetLabelActor()->GetVisibility() != 0 );
}

//! Factory method for Presentation.
//! \param[in] N Node to create a Presentation for.
//! \return new Presentation instance.
Handle(asiVisu_Prs) asiVisu_TolerantRangePrs::Instance(const Handle(ActAPI_INode)& N)
{
  return new asiVisu_TolerantRangePrs(N);
}
