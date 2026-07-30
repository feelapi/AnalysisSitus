//-----------------------------------------------------------------------------
// Created on: 29 July 2026
//-----------------------------------------------------------------------------
// Copyright (c) 2026, Sergey Slyadnev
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
#include <asiVisu_TolerantLabelsDataProvider.h>

// asiAlgo includes
#include <asiAlgo_PointCloudUtils.h>

// Active Data includes
#include <ActAPI_IPlotter.h>

// Standard includes
#include <iomanip>
#include <sstream>

//-----------------------------------------------------------------------------

asiVisu_TolerantLabelsDataProvider::asiVisu_TolerantLabelsDataProvider(const Handle(asiData_TolerantRangeNode)& node)
: asiVisu_LabelsDataProvider(node)
{}

//-----------------------------------------------------------------------------

bool asiVisu_TolerantLabelsDataProvider::HasAnchorPoints() const
{
  Handle(asiData_TolerantRangeNode)
    node = Handle(asiData_TolerantRangeNode)::DownCast(m_source);

  Handle(HRealArray) positions = node->GetLabelPositions();
  Handle(HRealArray) values    = node->GetLabelValues();

  // This predicate has to be exact rather than optimistic: the pipeline takes
  // it as a permission to dereference the anchors and to index the labels by
  // the number of anchors. There are no labels at all while the envelopes are
  // switched off, and a range holding no vertices or edges has none either.
  if ( positions.IsNull() || values.IsNull() )
    return false;

  return ( values->Length() > 0 ) && ( positions->Length() == values->Length()*3 );
}

//-----------------------------------------------------------------------------

Handle(asiAlgo_BaseCloud<double>)
  asiVisu_TolerantLabelsDataProvider::GetAnchorPoints() const
{
  Handle(HRealArray)
    positions = Handle(asiData_TolerantRangeNode)::DownCast(m_source)->GetLabelPositions();

  if ( positions.IsNull() )
    return nullptr;

  return asiAlgo_PointCloudUtils::AsCloudd(positions);
}

//-----------------------------------------------------------------------------

Handle(HStringArray)
  asiVisu_TolerantLabelsDataProvider::GetLabels() const
{
  Handle(HRealArray)
    values = Handle(asiData_TolerantRangeNode)::DownCast(m_source)->GetLabelValues();

  if ( values.IsNull() )
    return nullptr;

  Handle(HStringArray)
    labels = new HStringArray( values->Lower(), values->Upper(), TCollection_ExtendedString() );

  // The tolerances span many orders of magnitude, so a fixed-point notation
  // would either lose the small ones or bury the big ones in zeros.
  for ( int i = values->Lower(); i <= values->Upper(); ++i )
  {
    std::ostringstream os;
    os << std::setprecision(3) << values->Value(i);

    labels->SetValue( i, TCollection_ExtendedString( os.str().c_str() ) );
  }

  return labels;
}

//-----------------------------------------------------------------------------

int asiVisu_TolerantLabelsDataProvider::GetSize() const
{
  return 12; // Font size.
}

//-----------------------------------------------------------------------------

void asiVisu_TolerantLabelsDataProvider::GetColor(double& r, double& g, double& b) const
{
  // The labels share the color of the range they annotate.
  const int
    color = Handle(asiData_TolerantRangeNode)::DownCast(m_source)->GetColor();

  ActAPI_Color rgb = ActAPI_Color::IntToColor(color);

  r = rgb.Red();
  g = rgb.Green();
  b = rgb.Blue();
}

//-----------------------------------------------------------------------------

Handle(ActAPI_HParameterList)
  asiVisu_TolerantLabelsDataProvider::translationSources() const
{
  ActParamStream out;

  out << m_source->Parameter(asiData_TolerantRangeNode::PID_LabelPos)
      << m_source->Parameter(asiData_TolerantRangeNode::PID_LabelValue)
      << m_source->Parameter(asiData_TolerantRangeNode::PID_Color);

  return out;
}
