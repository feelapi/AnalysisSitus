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

#ifndef asiEngine_TolerantShapes_h
#define asiEngine_TolerantShapes_h

// asiEngine includes
#include "asiEngine_Base.h"

// asiData includes
#include <asiData_PartNode.h>
#include <asiData_TolerantRangeNode.h>
#include <asiData_TolerantShapesNode.h>

#if !defined BUILD_ALGO_ONLY
  // asiVisu includes
  #include <asiVisu_PrsManager.h>
#endif

//-----------------------------------------------------------------------------

//! API for operating with Tolerant Shape data objects.
class asiEngine_TolerantShapes : public asiEngine_Base
{
public:

  //! Ctor.
  //! \param[in] model    Data Model instance.
  //! \param[in] progress progress notifier.
  //! \param[in] plotter  imperative plotter.
  asiEngine_TolerantShapes(const Handle(asiEngine_Model)& model,
                           ActAPI_ProgressEntry           progress = nullptr,
                           ActAPI_PlotterEntry            plotter  = nullptr)
  //
  : asiEngine_Base (model, progress, plotter)
#if !defined BUILD_ALGO_ONLY
  , m_prsMgr       (nullptr)
#endif
  {
    m_tolShapes = m_model->GetPartNode()->GetTolerantShapes();
  }

#if !defined BUILD_ALGO_ONLY
  //! Ctor.
  //! \param[in] model    Data Model instance.
  //! \param[in] prsMgr   Presentation Manager.
  //! \param[in] progress progress notifier.
  //! \param[in] plotter  imperative plotter.
  asiEngine_TolerantShapes(const Handle(asiEngine_Model)&             model,
                           const vtkSmartPointer<asiVisu_PrsManager>& prsMgr,
                           ActAPI_ProgressEntry                       progress = nullptr,
                           ActAPI_PlotterEntry                        plotter  = nullptr)
  //
  : asiEngine_Base (model, progress, plotter),
    m_prsMgr       (prsMgr)
  {
    m_tolShapes = m_model->GetPartNode()->GetTolerantShapes();
  }
#endif

public:

  //! Populates Tolerant Shapes Node with the results of tolerance analysis.
  //!
  //! Whether the tolerance envelopes (the spheres covering the vertices and the
  //! tubes surrounding the edges) are attached to the constructed ranges, and
  //! how they are scaled, is defined by the settings stored in the Tolerant
  //! Shapes Node, so store them there before calling this method.
  //!
  //! The number of the tolerance ranges is read from that Node as well.
  //!
  //! \param[in] shape shape in question.
  asiEngine_EXPORT void
    Populate(const TopoDS_Shape& shape);

  //! Redistributes the sub-shapes of the active part over the tolerance ranges
  //! using the number of ranges stored in the Tolerant Shapes Node. Unlike
  //! RebuildEnvelopes(), this recomputes the ranges themselves, so the existing
  //! range Nodes are dropped and created anew.
  //!
  //! To be invoked in a transactional scope.
  //!
  //! \return true in case of success, false -- otherwise.
  asiEngine_EXPORT bool
    RecomputeRanges();

  //! Rebuilds the tolerance envelopes of the already existing ranges using the
  //! settings stored in the Tolerant Shapes Node. This is what makes those
  //! settings live knobs in the parameter editor: the ranges themselves are
  //! not recomputed, only their envelopes.
  //!
  //! If the envelopes are switched off, they are dropped instead of rebuilt.
  //!
  //! To be invoked in a transactional scope.
  //!
  //! \return true if at least one range Node was processed.
  asiEngine_EXPORT bool
    RebuildEnvelopes();

  //! Cleans all nested ranges.
  asiEngine_EXPORT void
    Clean_All();

  //! Creates Data Node to store shapes within the specified tolerance
  //! range.
  //! \param[in] shape    shape to store.
  //! \param[in] colorNum color to use (integer mask for RGB bytes).
  //! \param[in] tolerMin min tolerance.
  //! \param[in] tolerMax max tolerance.
  //! \return newly created Range Node.
  asiEngine_EXPORT Handle(asiData_TolerantRangeNode)
    Create_Range(const TopoDS_Shape& shape,
                 const int           colorNum,
                 const double        tolerMin,
                 const double        tolerMax);

protected:

  //! Reads the envelope settings from the Tolerant Shapes Node and resolves
  //! everything that depends on the model itself: the reference size, the
  //! automatic tolerance threshold, and the magnification factor implied by
  //! the requested size of the worst tolerance.
  //! \param[in]  shape    the shape the envelopes are built for.
  //! \param[out] sizeRef  the diagonal of the bounding box of the shape.
  //! \param[out] defl     the linear deflection the faceter would use.
  //! \param[out] tolerMin the resolved tolerance threshold.
  //! \param[out] mode     the kinds of envelopes to construct.
  //! \param[out] scale    the resolved magnification factor.
  asiEngine_EXPORT void
    envelopeSettings(const TopoDS_Shape& shape,
                     double&             sizeRef,
                     double&             defl,
                     double&             tolerMin,
                     int&                mode,
                     double&             scale);

  //! Constructs the tolerance envelopes for the sub-shapes packed in the range
  //! compound of the passed Node and stores them there together with the labels
  //! reporting the tolerance values. Everything is stored even when nothing is
  //! constructed: assigning the nulls is how the envelopes which are no longer
  //! wanted get removed.
  //! \param[in] range_n    the range Node to fill.
  //! \param[in] sizeRef    the diagonal of the bounding box of the whole model.
  //! \param[in] defl       the linear deflection for the edges.
  //! \param[in] tolerMin   the tolerance threshold.
  //! \param[in] mode       the kinds of envelopes to construct.
  //! \param[in] scale      the magnification factor.
  //! \param[in] nbSpheres  accumulator for the number of the constructed spheres.
  //! \param[in] nbTubes    accumulator for the number of the constructed tubes.
  asiEngine_EXPORT void
    buildEnvelope(const Handle(asiData_TolerantRangeNode)& range_n,
                  const double                             sizeRef,
                  const double                             defl,
                  const double                             tolerMin,
                  const int                                mode,
                  const double                             scale,
                  int&                                     nbSpheres,
                  int&                                     nbTubes);

  //! Drops the tolerance envelope from the passed range Node. The label is left
  //! alone: the labels do not depend on the envelopes in any way.
  //! \param[in] range_n the range Node to clean up.
  asiEngine_EXPORT void
    clearEnvelope(const Handle(asiData_TolerantRangeNode)& range_n);

  //! Stores the label of the passed range: the anchor point and the tolerance
  //! value of the worst sub-shape of that range. This has nothing to do with
  //! the envelopes and does not build any geometry, so a range is annotated
  //! whether or not its spheres and tubes are there.
  //! \param[in] range_n  the range Node to annotate.
  //! \param[in] nbLabels accumulator for the number of the stored labels.
  asiEngine_EXPORT void
    buildLabel(const Handle(asiData_TolerantRangeNode)& range_n,
               int&                                     nbLabels);

protected:

  Handle(asiData_TolerantShapesNode) m_tolShapes; //!< Tolerant shapes Node.

#if !defined BUILD_ALGO_ONLY
  vtkSmartPointer<asiVisu_PrsManager> m_prsMgr; //!< Presentation Manager.
#endif

};

#endif
