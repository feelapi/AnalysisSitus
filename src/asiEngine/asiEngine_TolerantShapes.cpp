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
#include <asiEngine_TolerantShapes.h>

// asiAlgo includes
#include <asiAlgo_CheckToler.h>
#include <asiAlgo_CheckValidity.h>
#include <asiAlgo_MeshConvert.h>
#include <asiAlgo_MeshGen.h>
#include <asiAlgo_TolerantEnvelope.h>
#include <asiAlgo_Utils.h>

// OCCT includes
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepBndLib.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Iterator.hxx>

#if !defined BUILD_ALGO_ONLY
  // asiVisu includes
  #include <asiVisu_MeshResultUtils.h>
#endif

//-----------------------------------------------------------------------------

void asiEngine_TolerantShapes::Populate(const TopoDS_Shape& shape)
{
  const int numRanges = m_tolShapes->GetNumRanges();
  //
  if ( numRanges < 1 )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "The number of tolerance ranges should be positive.");
    return;
  }

  // Use small value to expand a bit the extreme tolerance ranges to
  // compensate round-off errors.
  const double resolution = Precision::Confusion()*0.1;

  // Get max and min possible tolerances.
  asiAlgo_CheckValidity checker;
  //
  const double minToler  = Precision::Confusion() - resolution;
  const double maxToler  = checker.GetMaxTolerance(shape) + resolution;
  const double tolerStep = (maxToler - minToler) / numRanges;

#if !defined BUILD_ALGO_ONLY
  // Initialize lookup table.
  vtkSmartPointer<vtkLookupTable>
    lookupTable = asiVisu_MeshResultUtils::InitLookupTable(minToler, maxToler);
  //
  lookupTable->ForceBuild();
#endif

  // Generate tolerance ranges.
  std::vector<double> tolerRanges;
  //
  for ( int k = 0; k <= numRanges; ++k )
  {
    const double nextToler = minToler + k*tolerStep;
    //
    tolerRanges.push_back(nextToler);
  }

  std::vector<TopoDS_Shape> tolerShapes;
  TopoDS_Shape outOfRangeMin, outOfRangeMax;

  // Analyze tolerances.
  asiAlgo_CheckToler CheckTolerances(shape, m_progress, m_plotter);
  //
  if ( !CheckTolerances.PerformRanges(tolerRanges,
                                      tolerShapes,
                                      outOfRangeMin,
                                      outOfRangeMax) )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "Tolerance check failed.");
    return;
  }

#if !defined BUILD_ALGO_ONLY
  if ( m_prsMgr )
  {
    m_model->GetPartNode()->RemoveUserFlags(NodeFlag_IsPresentationVisible);
    m_prsMgr->DeRenderPresentation( m_model->GetPartNode() );
  }

  float     colorOutOfRangeRGB[3] = {0.25, 0.25, 0.25};
  const int colorOutOfRange       = ActAPI_Color::ColorToInt(colorOutOfRangeRGB[0],
                                                             colorOutOfRangeRGB[1],
                                                             colorOutOfRangeRGB[2]);

  // The envelope settings are shared by all the ranges: they are judged
  // against the size of the whole model and not against the bounding box of an
  // individual range, and the tolerance threshold is resolved once.
  const bool buildEnvelopes = m_tolShapes->GetEnvShow();

  double sizeRef = 0., defl = 0., resolvedTolerMin = 0., scale = 1.;
  int    envelopeMode = asiAlgo_TolerantEnvelope::Mode_All;
  //
  if ( buildEnvelopes )
    this->envelopeSettings(shape, sizeRef, defl, resolvedTolerMin, envelopeMode, scale);

  int nbSpheres = 0, nbTubes = 0, nbLabels = 0;

  // Attaches the tolerance envelopes to the just created range Node and
  // actualizes its presentation.
  auto finalizeRange = [&](const Handle(asiData_TolerantRangeNode)& range_n)
  {
    if ( range_n.IsNull() || !range_n->IsWellFormed() )
      return;

    // The label does not depend on the envelope, so it is stored either way.
    this->buildLabel(range_n, nbLabels);

    if ( buildEnvelopes )
      this->buildEnvelope(range_n, sizeRef, defl, resolvedTolerMin,
                          envelopeMode, scale, nbSpheres, nbTubes);

    if ( m_prsMgr )
      m_prsMgr->Actualize(range_n);
  };

  // Create Node for out-of-range shape.
  if ( !outOfRangeMin.IsNull() )
  {
    // Create Data Node.
    Handle(asiData_TolerantRangeNode)
      range_n = Create_Range(outOfRangeMin, colorOutOfRange, -Precision::Infinite(), tolerRanges[0]);
    //
    finalizeRange(range_n);
  }

  // Create Node for out-of-range shape.
  if ( !outOfRangeMax.IsNull() )
  {
    // Create Data Node.
    Handle(asiData_TolerantRangeNode)
      range_n = Create_Range(outOfRangeMax, colorOutOfRange, tolerRanges[tolerRanges.size() - 1], Precision::Infinite());
    //
    finalizeRange(range_n);
  }

  // Create Data Nodes for the tolerance ranges.
  for ( size_t k = 0; k < tolerShapes.size(); ++k )
  {
    if ( tolerShapes[k].IsNull() )
      continue;

    // Get the corresponding tolerance range.
    const double rangeMin = tolerRanges[k];
    const double rangeMax = tolerRanges[k+1];
    const double rangeMid = (rangeMin + rangeMax)*0.5;

    // Choose color.
    double colorRGB[3] = {0.0, 0.0, 0.0};
    lookupTable->GetColor(rangeMid, colorRGB);
    //
    const int color = ActAPI_Color::ColorToInt(colorRGB[0], colorRGB[1], colorRGB[2]);

    // Create Data Node.
    Handle(asiData_TolerantRangeNode)
      range_n = Create_Range(tolerShapes[k], color, rangeMin, rangeMax);
    //
    finalizeRange(range_n);
  }

  m_progress.SendLogMessage( LogInfo(Normal) << "Attached %1 label(s) to the tolerance ranges."
                                             << nbLabels );

  if ( buildEnvelopes )
  {
    m_progress.SendLogMessage( LogInfo(Normal) << "Attached %1 sphere(s) and %2 tube(s) "
                                                  "to the tolerance ranges "
                                                  "(threshold is %3, scale is %4)."
                                               << nbSpheres << nbTubes
                                               << resolvedTolerMin << scale );
    //
    if ( !nbSpheres && !nbTubes )
      m_progress.SendLogMessage( LogInfo(Normal) << "No sub-shape has a tolerance "
                                                    "greater than %1 (max tolerance is %2)."
                                                 << resolvedTolerMin << maxToler );
  }
#endif
}

//-----------------------------------------------------------------------------

void asiEngine_TolerantShapes::envelopeSettings(const TopoDS_Shape& shape,
                                                double&             sizeRef,
                                                double&             defl,
                                                double&             tolerMin,
                                                int&                mode,
                                                double&             scale)
{
  Bnd_Box aabb;
  BRepBndLib::Add(shape, aabb);
  //
  sizeRef = aabb.IsVoid() ? 0. : Sqrt( aabb.SquareExtent() );

  // The deflection of the whole model: the individual ranges must not derive
  // their own from the handful of sub-shapes they happen to hold.
  defl = asiAlgo_MeshGen::AutoSelectLinearDeflection(shape);

  asiAlgo_CheckValidity checker;
  const double maxToler = checker.GetMaxTolerance(shape);

  // The stored settings.
  const bool   normalize = m_tolShapes->GetEnvNormalize();
  const double maxSize   = m_tolShapes->GetEnvMaxSize();
  //
  mode = m_tolShapes->GetEnvMode();

  // The threshold below which the sub-shapes are not meshed is not worth a
  // knob of its own: at the true scale it has a floor of
  // `Precision::Confusion()` because a sphere of that radius costs triangles and
  // shows nothing, while under normalization it does show, so only the
  // relative criterion remains. Otherwise asking for normalization on a
  // healthy model would still yield an empty picture, which is exactly the
  // situation the normalization is there to fix.
  tolerMin = normalize ? maxToler*0.01
                       : asiAlgo_TolerantEnvelope::AutoThreshold(maxToler);

  /* Resolve the magnification factor. */

  scale = 1.;
  //
  if ( normalize && (maxToler > 0.) )
  {
    // The worst tolerance in the model is rendered with the requested size,
    // and everything else is scaled by the same factor. Without an explicitly
    // requested size, take a small fraction of the model as a starting point:
    // big enough to be seen, small enough not to bury the part.
    const double target = (maxSize > 0.) ? maxSize : sizeRef*0.02;
    //
    if ( target > 0. )
      scale = target/maxToler;
  }
}

//-----------------------------------------------------------------------------

bool asiEngine_TolerantShapes::RecomputeRanges()
{
  // The ranges are recomputed for the whole part: whatever sub-shapes were
  // selected when the analysis was first run is long gone by now.
  TopoDS_Shape part = m_model->GetPartNode()->GetShape();
  //
  if ( part.IsNull() )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "There is no part to analyze.");
    return false;
  }

  this->Clean_All();
  this->Populate(part);

  return true;
}

//-----------------------------------------------------------------------------

bool asiEngine_TolerantShapes::RebuildEnvelopes()
{
  if ( m_tolShapes.IsNull() || !m_tolShapes->IsWellFormed() )
    return false;

  TopoDS_Shape part = m_model->GetPartNode()->GetShape();
  //
  if ( part.IsNull() )
    return false;

  // Switching the envelopes off drops their meshes rather than hiding them:
  // the ranges are what the tree is about, and a range Node carrying an
  // invisible mesh would only be a trap for the next reader.
  const bool show = m_tolShapes->GetEnvShow();

  double sizeRef = 0., defl = 0., tolerMin = 0., scale = 1.;
  int    mode = asiAlgo_TolerantEnvelope::Mode_All;
  //
  if ( show )
    this->envelopeSettings(part, sizeRef, defl, tolerMin, mode, scale);

  int nbSpheres = 0, nbTubes = 0, nbLabels = 0, nbRanges = 0;

  for ( Handle(ActAPI_IChildIterator) cit = m_tolShapes->GetChildIterator(true); cit->More(); cit->Next() )
  {
    Handle(asiData_TolerantRangeNode)
      range_n = Handle(asiData_TolerantRangeNode)::DownCast( cit->Value() );
    //
    if ( range_n.IsNull() || !range_n->IsWellFormed() )
      continue;

    // The label does not depend on the envelope, so it survives switching the
    // spheres and the tubes off.
    this->buildLabel(range_n, nbLabels);

    if ( show )
      this->buildEnvelope(range_n, sizeRef, defl, tolerMin, mode, scale,
                          nbSpheres, nbTubes);
    else
      this->clearEnvelope(range_n);
    //
    ++nbRanges;

#if !defined BUILD_ALGO_ONLY
    if ( m_prsMgr )
      m_prsMgr->Actualize(range_n);
#endif
  }

  if ( !nbRanges )
  {
    m_progress.SendLogMessage(LogWarn(Normal) << "There are no tolerance ranges to rebuild. "
                                                 "Run 'check-toler' first.");
    return false;
  }

  if ( show )
    m_progress.SendLogMessage( LogInfo(Normal) << "Rebuilt the envelopes of %1 range(s): "
                                                  "%2 sphere(s) and %3 tube(s) at the scale "
                                                  "of %4."
                                               << nbRanges << nbSpheres << nbTubes << scale );
  else
    m_progress.SendLogMessage( LogInfo(Normal) << "Dropped the envelopes of %1 range(s)."
                                               << nbRanges );
  //
  m_progress.SendLogMessage( LogInfo(Normal) << "Kept %1 label(s)." << nbLabels );

  return true;
}

//-----------------------------------------------------------------------------

void asiEngine_TolerantShapes::clearEnvelope(const Handle(asiData_TolerantRangeNode)& range_n)
{
  range_n->SetEnvelope(nullptr);
}

//-----------------------------------------------------------------------------

void asiEngine_TolerantShapes::buildLabel(const Handle(asiData_TolerantRangeNode)& range_n,
                                          int&                                     nbLabels)
{
  const TopoDS_Shape rangeShape = range_n->GetShape();
  //
  if ( rangeShape.IsNull() )
  {
    range_n->SetLabels(nullptr, nullptr);
    return;
  }

  // A range holds the sub-shapes of a narrow tolerance band, so one label per
  // range is enough and it goes to the worst offender of that band. Only the
  // loose vertices and edges are considered, for the same reason as in
  // buildEnvelope(): the nested sub-shapes belong to the other ranges.
  double       worstToler = -1.;
  TopoDS_Shape worstShape;
  //
  for ( TopoDS_Iterator it(rangeShape); it.More(); it.Next() )
  {
    const TopoDS_Shape&    subShape = it.Value();
    const TopAbs_ShapeEnum type     = subShape.ShapeType();

    double toler = -1.;
    //
    if ( type == TopAbs_VERTEX )
      toler = BRep_Tool::Tolerance( TopoDS::Vertex(subShape) );
    else if ( type == TopAbs_EDGE )
      toler = BRep_Tool::Tolerance( TopoDS::Edge(subShape) );
    else
      continue;

    if ( toler > worstToler )
    {
      worstToler = toler;
      worstShape = subShape;
    }
  }
  //
  if ( worstShape.IsNull() )
  {
    range_n->SetLabels(nullptr, nullptr);
    return;
  }

  // Resolve the anchor point. No tessellation and no envelope is involved: a
  // vertex speaks for itself and an edge is anchored at its middle.
  gp_Pnt anchor;
  //
  if ( worstShape.ShapeType() == TopAbs_VERTEX )
  {
    anchor = BRep_Tool::Pnt( TopoDS::Vertex(worstShape) );
  }
  else
  {
    try
    {
      BRepAdaptor_Curve bac( TopoDS::Edge(worstShape) );
      //
      anchor = bac.Value( ( bac.FirstParameter() + bac.LastParameter() )*0.5 );
    }
    catch ( ... )
    {
      range_n->SetLabels(nullptr, nullptr);
      return;
    }
  }

  Handle(HRealArray) positions = new HRealArray(0, 2, 0.);
  Handle(HRealArray) tolers    = new HRealArray(0, 0, 0.);
  //
  positions->SetValue( 0, anchor.X() );
  positions->SetValue( 1, anchor.Y() );
  positions->SetValue( 2, anchor.Z() );
  //
  tolers->SetValue(0, worstToler);

  range_n->SetLabels(positions, tolers);
  //
  ++nbLabels;
}

//-----------------------------------------------------------------------------

void asiEngine_TolerantShapes::buildEnvelope(const Handle(asiData_TolerantRangeNode)& range_n,
                                             const double                             sizeRef,
                                             const double                             defl,
                                             const double                             tolerMin,
                                             const int                                mode,
                                             const double                             scale,
                                             int&                                     nbSpheres,
                                             int&                                     nbTubes)
{
  const TopoDS_Shape rangeShape = range_n->GetShape();
  //
  if ( rangeShape.IsNull() )
  {
    this->clearEnvelope(range_n);
    return;
  }

  // A range compound packs the sub-shapes of all types. Only the loose
  // vertices and edges are of interest here, and they are taken as they are:
  // exploring them would pull in the vertices of the edges and the sub-shapes
  // of the faces, all of which belong to the other ranges.
  TopoDS_Compound comp;
  BRep_Builder().MakeCompound(comp);
  //
  bool hasAny = false;
  //
  for ( TopoDS_Iterator it(rangeShape); it.More(); it.Next() )
  {
    const TopAbs_ShapeEnum type = it.Value().ShapeType();
    //
    if ( type == TopAbs_VERTEX || type == TopAbs_EDGE )
    {
      BRep_Builder().Add(comp, it.Value());
      hasAny = true;
    }
  }
  //
  if ( !hasAny )
  {
    this->clearEnvelope(range_n);
    return;
  }

  // The per-range progress messages would flood the log, so the algorithm is
  // kept quiet here and the caller reports the totals.
  asiAlgo_TolerantEnvelope envelope(comp, nullptr, nullptr);
  //
  envelope.SetSizeReference(sizeRef);
  envelope.SetDeflection(defl);
  envelope.SetExploreSubShapes(false);
  envelope.SetScale(scale);
  //
  if ( !envelope.Perform(mode, tolerMin) )
  {
    this->clearEnvelope(range_n);
    return;
  }

  nbSpheres += envelope.GetNbSpheres();
  nbTubes   += envelope.GetNbTubes();

  Handle(Poly_Triangulation) tess = envelope.GetEnvelope();
  //
  if ( tess.IsNull() )
  {
    this->clearEnvelope(range_n);
    return;
  }

  Handle(ActData_Mesh) mesh;
  //
  if ( !asiAlgo_MeshConvert::ToPersistent(tess, mesh) )
  {
    m_progress.SendLogMessage(LogWarn(Normal) << "Failed to convert a tolerance envelope to a persistent mesh.");
    //
    this->clearEnvelope(range_n);
    return;
  }

  range_n->SetEnvelope(mesh);
}

//-----------------------------------------------------------------------------

void asiEngine_TolerantShapes::Clean_All()
{
  Handle(ActAPI_HNodeList) nodesToDelete = new ActAPI_HNodeList;

  // Gather all child Nodes.
  for ( Handle(ActAPI_IChildIterator) cit = m_tolShapes->GetChildIterator(true); cit->More(); cit->Next() )
  {
    Handle(ActAPI_INode) node = cit->Value();
    //
    if ( node.IsNull() || !node->IsWellFormed() )
      continue;

    nodesToDelete->Append(node);

#if !defined BUILD_ALGO_ONLY
    // Clean up presentation.
    if ( m_prsMgr && m_prsMgr->IsPresented(node) )
      m_prsMgr->DeletePresentation(node);
#endif
  }

  // Delete all Nodes collected for removal.
  for ( ActAPI_NodeList::Iterator nit( *nodesToDelete.operator->() ); nit.More(); nit.Next() )
    m_model->DeleteNode( nit.Value()->GetId() );
}

//-----------------------------------------------------------------------------

Handle(asiData_TolerantRangeNode)
  asiEngine_TolerantShapes::Create_Range(const TopoDS_Shape& shape,
                                         const int           colorNum,
                                         const double        tolerMin,
                                         const double        tolerMax)
{
  // Add Range Node to the corresponding Partition.
  Handle(asiData_TolerantRangeNode)
    range_n = Handle(asiData_TolerantRangeNode)::DownCast( asiData_TolerantRangeNode::Instance() );
  //
  m_model->Partition(asiEngine_Model::Partition_TolerantRange)->AddNode(range_n);

  // Generate name.
  TCollection_ExtendedString range_name("Range");
  range_name += " [";
  range_name += tolerMin;
  range_name += ", ";
  range_name += tolerMax;
  range_name += "]";

  // Initialize.
  range_n->Init();
  range_n->SetUserFlags(NodeFlag_IsPresentedInPartView | NodeFlag_IsPresentationVisible);
  range_n->SetName(range_name);
  range_n->SetShape(shape);
  range_n->SetColor(colorNum);
  range_n->SetMinToler(tolerMin);
  range_n->SetMaxToler(tolerMax);

  // Add as child.
  m_tolShapes->AddChildNode(range_n);

  // Return the just created Node.
  return range_n;
}
