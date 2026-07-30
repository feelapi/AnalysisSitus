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

#ifndef asiVisu_TolerantLabelsDataProvider_h
#define asiVisu_TolerantLabelsDataProvider_h

// asiVisu includes
#include <asiVisu_LabelsDataProvider.h>

// asiData includes
#include <asiData_TolerantRangeNode.h>

//! Data provider for the labels of the tolerance envelopes. The labels report
//! the tolerance values which the spheres and the tubes are built for. That is
//! what makes the envelopes readable once they are magnified: the picture
//! tells you where the trouble is, while the labels tell you how much of it
//! there is.
class asiVisu_TolerantLabelsDataProvider : public asiVisu_LabelsDataProvider
{
  // OCCT RTTI
  DEFINE_STANDARD_RTTI_INLINE(asiVisu_TolerantLabelsDataProvider, asiVisu_LabelsDataProvider)

public:

  asiVisu_EXPORT
    asiVisu_TolerantLabelsDataProvider(const Handle(asiData_TolerantRangeNode)& node);

public:

  asiVisu_EXPORT virtual bool
    HasAnchorPoints() const;

  asiVisu_EXPORT virtual Handle(asiAlgo_BaseCloud<double>)
    GetAnchorPoints() const;

  asiVisu_EXPORT virtual Handle(HStringArray)
    GetLabels() const;

  asiVisu_EXPORT virtual int
    GetSize() const;

  asiVisu_EXPORT virtual void
    GetColor(double& r, double& g, double& b) const;

private:

  virtual Handle(ActAPI_HParameterList)
    translationSources() const;

};

#endif
