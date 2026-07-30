//-----------------------------------------------------------------------------
// Created on: 18 April 2018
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
#include <asiData_TolerantShapesNode.h>

// Active Data includes
#include <ActData_ParameterFactory.h>

//-----------------------------------------------------------------------------

//! Default constructor. Registers all involved Parameters.
asiData_TolerantShapesNode::asiData_TolerantShapesNode() : ActData_BaseNode()
{
  REGISTER_PARAMETER(Name,  PID_Name);
  REGISTER_PARAMETER(Int,   PID_NumRanges);
  //
  REGISTER_PARAMETER(Group, PID_GroupEnv);
  REGISTER_PARAMETER(Bool,  PID_EnvShow);
  REGISTER_PARAMETER(Bool,  PID_EnvNormalize);
  REGISTER_PARAMETER(Real,  PID_EnvMaxSize);
  REGISTER_PARAMETER(Int,   PID_EnvMode);
}

//! Returns new DETACHED instance of the Node ensuring its correct
//! allocation in a heap.
//! \return new instance of the Node.
Handle(ActAPI_INode) asiData_TolerantShapesNode::Instance()
{
  return new asiData_TolerantShapesNode();
}

//! Performs initial actions required to make this Node WELL-FORMED.
void asiData_TolerantShapesNode::Init()
{
  // Initialize name Parameter
  this->InitParameter(PID_Name, "Name");

  // The number of ranges is editable: changing it redistributes the tolerant
  // sub-shapes without the user having to re-run the command.
  this->InitParameter(PID_NumRanges, "Number of ranges", "Toler_NumRanges", ParameterFlag_IsVisible, true);
  //
  this->SetNumRanges(10);

  // The envelope settings are editable in the parameter editor. By default the
  // envelopes are drawn at the true scale, which is the honest picture but
  // makes them sub-pixel on any reasonably healthy model. Normalization trades
  // that honesty for visibility: the worst tolerance in the model is rendered
  // with the given size and all the others are scaled by the same factor, so
  // the envelopes stay comparable with each other but not with the part.
  this->InitParameter(PID_GroupEnv,     "Tolerance envelopes",        "",             ParameterFlag_IsVisible, true);
  this->InitParameter(PID_EnvShow,      "Show envelopes",             "",             ParameterFlag_IsVisible, true);
  this->InitParameter(PID_EnvNormalize, "Normalize to max tolerance", "",             ParameterFlag_IsVisible, true);
  this->InitParameter(PID_EnvMaxSize,   "Max tolerance size", "Toler_EnvMaxSize",     ParameterFlag_IsVisible, true);

  this->SetEnvShow      ( false );
  this->SetEnvNormalize ( false );
  this->SetEnvMaxSize   ( 0.0 );
  this->SetEnvMode      ( 0x03 );
}

//-----------------------------------------------------------------------------

//! \return the number of the tolerance ranges to distribute the sub-shapes over.
int asiData_TolerantShapesNode::GetNumRanges() const
{
  return ActParamTool::AsInt( this->Parameter(PID_NumRanges) )->GetValue();
}

//-----------------------------------------------------------------------------

//! Sets the number of the tolerance ranges.
//! \param[in] numRanges the number of ranges to set.
void asiData_TolerantShapesNode::SetNumRanges(const int numRanges)
{
  ActParamTool::AsInt( this->Parameter(PID_NumRanges) )->SetValue(numRanges);
}

//-----------------------------------------------------------------------------

//! \return true if the tolerance envelopes are built and shown.
bool asiData_TolerantShapesNode::GetEnvShow() const
{
  return ActParamTool::AsBool( this->Parameter(PID_EnvShow) )->GetValue();
}

//-----------------------------------------------------------------------------

//! Enables/disables the tolerance envelopes.
//! \param[in] on true to build and show the envelopes, false to drop them.
void asiData_TolerantShapesNode::SetEnvShow(const bool on)
{
  ActParamTool::AsBool( this->Parameter(PID_EnvShow) )->SetValue(on);
}

//-----------------------------------------------------------------------------

//! \return true if the envelopes are normalized to the max tolerance.
bool asiData_TolerantShapesNode::GetEnvNormalize() const
{
  return ActParamTool::AsBool( this->Parameter(PID_EnvNormalize) )->GetValue();
}

//-----------------------------------------------------------------------------

//! Enables/disables the normalization of the envelopes to the max tolerance.
//! \param[in] on true to normalize, false to draw at the true scale.
void asiData_TolerantShapesNode::SetEnvNormalize(const bool on)
{
  ActParamTool::AsBool( this->Parameter(PID_EnvNormalize) )->SetValue(on);
}

//-----------------------------------------------------------------------------

//! \return the size to render the worst tolerance with when normalizing.
double asiData_TolerantShapesNode::GetEnvMaxSize() const
{
  return ActParamTool::AsReal( this->Parameter(PID_EnvMaxSize) )->GetValue();
}

//-----------------------------------------------------------------------------

//! Sets the size to render the worst tolerance with when normalizing.
//! \param[in] size the size to set. A non-positive value asks for the default
//!                 size derived from the dimensions of the model.
void asiData_TolerantShapesNode::SetEnvMaxSize(const double size)
{
  ActParamTool::AsReal( this->Parameter(PID_EnvMaxSize) )->SetValue(size);
}

//-----------------------------------------------------------------------------

//! \return the kinds of the envelopes to build.
int asiData_TolerantShapesNode::GetEnvMode() const
{
  return ActParamTool::AsInt( this->Parameter(PID_EnvMode) )->GetValue();
}

//-----------------------------------------------------------------------------

//! Sets the kinds of the envelopes to build.
//! \param[in] mode the bit mask to set (see asiAlgo_TolerantEnvelope::Mode).
void asiData_TolerantShapesNode::SetEnvMode(const int mode)
{
  ActParamTool::AsInt( this->Parameter(PID_EnvMode) )->SetValue(mode);
}

//-----------------------------------------------------------------------------
// Generic naming
//-----------------------------------------------------------------------------

//! Accessor for the Node's name.
//! \return name of the Node.
TCollection_ExtendedString asiData_TolerantShapesNode::GetName()
{
  return ActParamTool::AsName( this->Parameter(PID_Name) )->GetValue();
}

//! Sets name for the Node.
//! \param[in] name name to set.
void asiData_TolerantShapesNode::SetName(const TCollection_ExtendedString& name)
{
  ActParamTool::AsName( this->Parameter(PID_Name) )->SetValue(name);
}
