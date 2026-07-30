//-----------------------------------------------------------------------------
// Created on: 27 July 2026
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
#include <asiAlgo_TolerantEnvelope.h>

// asiAlgo includes
#include <asiAlgo_MeshGen.h>
#include <asiAlgo_Timer.h>

// OCCT includes
#include <Bnd_Box.hxx>
#include <BRep_Tool.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepBndLib.hxx>
#include <GCPnts_QuasiUniformDeflection.hxx>
#include <gp.hxx>
#include <Poly_Polygon3D.hxx>
#include <Poly_PolygonOnTriangulation.hxx>
#include <Precision.hxx>
#include <TopExp.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Iterator.hxx>
#include <TopTools_IndexedMapOfShape.hxx>

// Standard includes
#include <algorithm>

//-----------------------------------------------------------------------------

namespace
{
  //! The max number of the samples around a tube.
  static const int MaxTubeSectors = 16;

  //! Returns any unit vector orthogonal to the passed one.
  static gp_Dir AnyOrthogonal(const gp_Dir& dir)
  {
    // Cross the direction in question with the coordinate axis it is the
    // least aligned with: this way the cross product never degenerates.
    const double ax = Abs( dir.X() ), ay = Abs( dir.Y() ), az = Abs( dir.Z() );
    //
    gp_Dir axis = gp::DZ();
    //
    if ( ax <= ay && ax <= az )
      axis = gp::DX();
    else if ( ay <= ax && ay <= az )
      axis = gp::DY();

    return dir.Crossed(axis);
  }
}

//-----------------------------------------------------------------------------

double asiAlgo_TolerantEnvelope::AutoThreshold(const double maxToler)
{
  return std::max(Precision::Confusion()*10., maxToler*0.01);
}

//-----------------------------------------------------------------------------

asiAlgo_TolerantEnvelope::asiAlgo_TolerantEnvelope(const TopoDS_Shape&  shape,
                                                   ActAPI_ProgressEntry progress,
                                                   ActAPI_PlotterEntry  plotter)
: ActAPI_IAlgorithm ( progress, plotter ),
  m_shape           ( shape ),
  m_nbSpheres         ( 0 ),
  m_nbTubes         ( 0 ),
  m_tolerMin        ( 0. ),
  m_deflection      ( 0. ),
  m_maxToler        ( 0. ),
  m_diagonal        ( 0. ),
  m_diagonalRef     ( 0. ),
  m_bExplore        ( true ),
  m_scale           ( 1. )
{}

//-----------------------------------------------------------------------------

bool asiAlgo_TolerantEnvelope::Perform(const int    mode,
                                       const double tolerMin)
{
  m_spheres.Nullify();
  m_tubes.Nullify();
  //
  m_nbSpheres = m_nbTubes = 0;
  m_maxToler = m_diagonal = 0.;

  if ( m_shape.IsNull() )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "The shape to analyze is null.");
    return false;
  }

  TIMER_NEW
  TIMER_GO

  // The reference size is used for all the scale-dependent decisions: the
  // tessellation resolution and the discretization deflection.
  if ( m_diagonalRef > 0. )
  {
    m_diagonal = m_diagonalRef;
  }
  else
  {
    Bnd_Box aabb;
    BRepBndLib::Add(m_shape, aabb);
    //
    m_diagonal = aabb.IsVoid() ? 0. : Sqrt( aabb.SquareExtent() );
  }

  // The fallback deflection for the edges which carry no polygon yet: the very
  // deflection the faceter would choose, so that a tube discretized here
  // matches the edge the viewer would draw. When the analyzed shape is only a
  // subset of a model, the caller is expected to impose the deflection of the
  // whole model through SetDeflection().
  if ( m_deflection <= 0. )
    m_deflection = asiAlgo_MeshGen::AutoSelectLinearDeflection(m_shape);

  // Collect the sub-shapes to analyze.
  TopTools_IndexedMapOfShape allVertices, allEdges;
  //
  if ( m_bExplore )
  {
    TopExp::MapShapes(m_shape, TopAbs_VERTEX, allVertices);
    TopExp::MapShapes(m_shape, TopAbs_EDGE,   allEdges);
  }
  else
  {
    for ( TopoDS_Iterator it(m_shape); it.More(); it.Next() )
    {
      if ( it.Value().ShapeType() == TopAbs_VERTEX )
        allVertices.Add( it.Value() );
      //
      else if ( it.Value().ShapeType() == TopAbs_EDGE )
        allEdges.Add( it.Value() );
    }
  }

  // Gather the tolerant sub-shapes.
  std::vector< std::pair<double, TopoDS_Shape> > allSubShapes;

  if ( mode & Mode_Vertices )
  {
    for ( int k = 1; k <= allVertices.Extent(); ++k )
    {
      const double toler = BRep_Tool::Tolerance( TopoDS::Vertex( allVertices(k) ) );
      //
      m_maxToler = std::max(m_maxToler, toler);
      //
      allSubShapes.push_back( std::make_pair( toler, allVertices(k) ) );
    }
  }

  if ( mode & Mode_Edges )
  {
    for ( int k = 1; k <= allEdges.Extent(); ++k )
    {
      const TopoDS_Edge& edge = TopoDS::Edge( allEdges(k) );

      // The degenerated edges have no 3D curve to sweep a tube along.
      if ( BRep_Tool::Degenerated(edge) )
        continue;

      const double toler = BRep_Tool::Tolerance(edge);
      //
      m_maxToler = std::max(m_maxToler, toler);
      //
      allSubShapes.push_back( std::make_pair(toler, allEdges(k) ) );
    }
  }

  // Resolve the tolerance threshold. Meshing all sub-shapes of a healthy model
  // is a waste: the spheres of `Precision::Confusion()` radius are not visible
  // anyway, while their triangles are still there to render.
  m_tolerMin = (tolerMin >= 0.) ? tolerMin : AutoThreshold(m_maxToler);

  // Filter by the threshold.
  std::vector< std::pair<double, TopoDS_Shape> > candidates;
  //
  for ( size_t k = 0; k < allSubShapes.size(); ++k )
    if ( allSubShapes[k].first > m_tolerMin )
      candidates.push_back(allSubShapes[k]);

  if ( candidates.empty() )
  {
    m_progress.SendLogMessage( LogInfo(Normal) << "No sub-shape has a tolerance "
                                                 "greater than %1 (max tolerance is %2)."
                                              << m_tolerMin << m_maxToler );
    return true;
  }

  // Mesh buffers.
  std::vector<gp_Pnt>        sphereNodes, tubeNodes;
  std::vector<Poly_Triangle> sphereTris,  tubeTris;

  for ( size_t k = 0; k < candidates.size(); ++k )
  {
    const double        toler    = candidates[k].first;
    const TopoDS_Shape& subShape = candidates[k].second;

    // The primitives can be magnified to become visible at all, while the
    // selection above is always driven by the true tolerance values.
    const double radius = toler*m_scale;

    if ( subShape.ShapeType() == TopAbs_VERTEX )
    {
      this->addSphere(BRep_Tool::Pnt( TopoDS::Vertex(subShape) ),
                      radius, sphereNodes, sphereTris);
      //
      ++m_nbSpheres;
      continue;
    }

    const TopoDS_Edge& edge = TopoDS::Edge(subShape);

    // The guide polyline of the tube is the very polyline the edge is drawn
    // with, so that the tube hugs the edge instead of cutting its corners.
    std::vector<gp_Pnt> points;
    //
    try
    {
      if ( !this->edgePolyline(edge, points) )
        continue;
    }
    catch ( ... )
    {
      m_progress.SendLogMessage( LogWarn(Normal) << "Failed to discretize an edge; "
                                                    "its tube is skipped." );
      continue;
    }

    this->addTube(points, radius, tubeNodes, tubeTris);
    //
    ++m_nbTubes;
  }

  m_spheres = this->toTriangulation(sphereNodes, sphereTris);
  m_tubes = this->toTriangulation(tubeNodes, tubeTris);

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(m_progress, "Build tolerance envelopes")

  // Report. The tolerance-to-size ratio is the number that actually tells
  // whether the model is in trouble.
  m_progress.SendLogMessage( LogInfo(Normal) << "Built %1 sphere(s) and %2 tube(s) "
                                                "for the tolerances above %3."
                                             << m_nbSpheres << m_nbTubes << m_tolerMin );
  //
  if ( m_diagonal > Precision::Confusion() )
    m_progress.SendLogMessage( LogInfo(Normal) << "Max tolerance is %1, i.e., %2 "
                                                  "of the bounding box diagonal."
                                               << m_maxToler
                                               << m_maxToler/m_diagonal );

  return true;
}

//-----------------------------------------------------------------------------

bool asiAlgo_TolerantEnvelope::edgePolyline(const TopoDS_Edge&   edge,
                                            std::vector<gp_Pnt>& points) const
{
  points.clear();

  /* The polygon on triangulation is what the viewer draws the edge with, so it
     is the first choice. Following the same logic as the shape tessellator,
     the richer of the two polygons is taken: even for a conformal mesh their
     node counts may differ. */

  Handle(Poly_PolygonOnTriangulation) polyOn1, polyOn2;
  Handle(Poly_Triangulation)          poly1,   poly2;
  TopLoc_Location                     loc1,    loc2;
  //
  BRep_Tool::PolygonOnTriangulation(edge, polyOn1, poly1, loc1, 1);
  BRep_Tool::PolygonOnTriangulation(edge, polyOn2, poly2, loc2, 2);
  //
  Handle(Poly_PolygonOnTriangulation) polyOn = polyOn1;
  Handle(Poly_Triangulation)          poly   = poly1;
  TopLoc_Location                     loc    = loc1;
  //
  if ( !polyOn1.IsNull() && !polyOn2.IsNull() &&
       ( polyOn2->Nodes().Length() > polyOn1->Nodes().Length() ) )
  {
    polyOn = polyOn2;
    poly   = poly2;
    loc    = loc2;
  }

  if ( !polyOn.IsNull() && !poly.IsNull() )
  {
    const TColStd_Array1OfInteger& indices = polyOn->Nodes();
    //
    for ( int k = indices.Lower(); k <= indices.Upper(); ++k )
    {
      gp_Pnt P = poly->Node( indices(k) );
      //
      if ( !loc.IsIdentity() )
        P.Transform(loc);

      points.push_back(P);
    }

    return points.size() > 1;
  }

  /* An edge of a wire is not associated with any triangulation, but it may
     still carry an explicitly defined 3D polygon. */

  TopLoc_Location               loc3d;
  const Handle(Poly_Polygon3D)& polygon3d = BRep_Tool::Polygon3D(edge, loc3d);
  //
  if ( !polygon3d.IsNull() )
  {
    const TColgp_Array1OfPnt& nodes = polygon3d->Nodes();
    //
    for ( int k = nodes.Lower(); k <= nodes.Upper(); ++k )
    {
      gp_Pnt P = nodes(k);
      //
      if ( !loc3d.IsIdentity() )
        P.Transform(loc3d);

      points.push_back(P);
    }

    return points.size() > 1;
  }

  /* Nothing is tessellated yet, so discretize the 3D curve. The deflection is
     the one the faceter would choose for this model, not something derived
     from the tolerance: a tube of a magnified radius must still follow its
     edge, and a tube of a microscopic radius must not cost a million points. */

  double f, l;
  //
  if ( BRep_Tool::Curve(edge, f, l).IsNull() )
    return false;

  BRepAdaptor_Curve bac(edge);

  GCPnts_QuasiUniformDeflection deflector(bac, m_deflection);
  //
  if ( !deflector.IsDone() || deflector.NbPoints() < 2 )
    return false;

  for ( int i = 1; i <= deflector.NbPoints(); ++i )
    points.push_back( deflector.Value(i) );

  return points.size() > 1;
}

//-----------------------------------------------------------------------------

void asiAlgo_TolerantEnvelope::chooseResolution(const double radius,
                                                int&         nU,
                                                int&         nV) const
{
  const double ratio = (m_diagonal > Precision::Confusion()) ? radius/m_diagonal : 0.;

  if ( ratio < 0.001 )
  {
    nU = 8;  nV = 4;
  }
  else if ( ratio < 0.01 )
  {
    nU = 16; nV = 8;
  }
  else
  {
    nU = 32; nV = 16;
  }
}

//-----------------------------------------------------------------------------

void asiAlgo_TolerantEnvelope::addSphere(const gp_Pnt&               center,
                                         const double                radius,
                                         std::vector<gp_Pnt>&        nodes,
                                         std::vector<Poly_Triangle>& tris) const
{
  if ( radius <= 0. )
    return;

  int nU, nV;
  this->chooseResolution(radius, nU, nV);

  // The node indices are 1-based as prescribed by Poly_Triangulation.
  const int base = int( nodes.size() );

  // The poles.
  const int north = base + 1;
  const int south = base + 2;
  //
  nodes.push_back( gp_Pnt( center.X(), center.Y(), center.Z() + radius ) );
  nodes.push_back( gp_Pnt( center.X(), center.Y(), center.Z() - radius ) );

  // The rings in between the poles.
  const int ringStart = base + 3;
  //
  for ( int j = 0; j < nV - 1; ++j )
  {
    const double phi = M_PI*(j + 1)/nV;

    for ( int i = 0; i < nU; ++i )
    {
      const double theta = 2*M_PI*i/nU;

      nodes.push_back( gp_Pnt( center.X() + radius*Sin(phi)*Cos(theta),
                               center.Y() + radius*Sin(phi)*Sin(theta),
                               center.Z() + radius*Cos(phi) ) );
    }
  }

  // Returns the 1-based index of the i-th node in the j-th ring.
  auto ringNode = [ringStart, nU](const int j, const int i)
  {
    return ringStart + j*nU + (i % nU);
  };

  // The cap at the north pole.
  for ( int i = 0; i < nU; ++i )
    tris.push_back( Poly_Triangle( north, ringNode(0, i), ringNode(0, i + 1) ) );

  // The quads in between the rings.
  for ( int j = 0; j < nV - 2; ++j )
  {
    for ( int i = 0; i < nU; ++i )
    {
      const int A = ringNode(j,     i);
      const int B = ringNode(j,     i + 1);
      const int C = ringNode(j + 1, i);
      const int D = ringNode(j + 1, i + 1);

      tris.push_back( Poly_Triangle(A, C, D) );
      tris.push_back( Poly_Triangle(A, D, B) );
    }
  }

  // The cap at the south pole.
  for ( int i = 0; i < nU; ++i )
    tris.push_back( Poly_Triangle( south, ringNode(nV - 2, i + 1), ringNode(nV - 2, i) ) );
}

//-----------------------------------------------------------------------------

void asiAlgo_TolerantEnvelope::addTube(const std::vector<gp_Pnt>&  points,
                                       const double                radius,
                                       std::vector<gp_Pnt>&        nodes,
                                       std::vector<Poly_Triangle>& tris) const
{
  const int nbStations = int( points.size() );
  //
  if ( nbStations < 2 || radius <= 0. )
    return;

  int nU, nV;
  this->chooseResolution(radius, nU, nV);
  //
  // A tube is a diagnostic aid swept along a polyline which can be long, so
  // there is no point in spending as many samples around it as on a sphere.
  nU = std::min(nU, MaxTubeSectors);

  // The reference vector is propagated from station to station by parallel
  // transport. Recomputing it from scratch at every station would make the
  // tube twist around its guide curve.
  gp_Dir ref;
  bool   hasRef = false;

  std::vector<int> ringStarts;
  ringStarts.reserve(nbStations);

  for ( int k = 0; k < nbStations; ++k )
  {
    // The tangent follows the guide polyline itself: the tube is swept along
    // that polyline and not along the underlying curve, so the chords are
    // exactly the directions to use. The neighboring chords are averaged at
    // the interior stations to keep the sections from shearing at the corners.
    const int from = (k > 0)              ? k - 1 : k;
    const int to   = (k < nbStations - 1) ? k + 1 : k;
    //
    gp_Vec tangent(points[from], points[to]);
    //
    if ( tangent.Magnitude() < Precision::Confusion() )
    {
      // A duplicated station; fall back to any neighboring chord.
      tangent = gp_Vec( points[0], points[nbStations - 1] );
      //
      if ( tangent.Magnitude() < Precision::Confusion() )
        tangent = gp_Vec( gp::DZ() ); // A closed degenerate polyline.
    }
    //
    const gp_Dir T(tangent);

    // Parallel transport: project the previous reference vector onto the plane
    // orthogonal to the current tangent.
    gp_Vec projected = hasRef ? ( gp_Vec(ref) - gp_Vec(T)*( gp_Vec(ref).Dot( gp_Vec(T) ) ) )
                              : gp_Vec( AnyOrthogonal(T) );
    //
    if ( projected.Magnitude() < Precision::Confusion() )
      projected = gp_Vec( AnyOrthogonal(T) ); // The frame flipped over; restart it.

    const gp_Dir U(projected);
    const gp_Dir V = T.Crossed(U);
    //
    ref    = U;
    hasRef = true;

    // The 1-based index of the first node in the ring.
    ringStarts.push_back( int( nodes.size() ) + 1 );

    for ( int i = 0; i < nU; ++i )
    {
      const double theta = 2*M_PI*i/nU;
      //
      const gp_XYZ offset = U.XYZ()*( radius*Cos(theta) ) + V.XYZ()*( radius*Sin(theta) );

      nodes.push_back( gp_Pnt( points[k].XYZ() + offset ) );
    }
  }

  // Returns the 1-based index of the i-th node in the ring of the k-th station.
  auto ringNode = [&ringStarts, nU](const int k, const int i)
  {
    return ringStarts[k] + (i % nU);
  };

  // The lateral surface.
  for ( int k = 0; k < nbStations - 1; ++k )
  {
    for ( int i = 0; i < nU; ++i )
    {
      const int A = ringNode(k,     i);
      const int B = ringNode(k,     i + 1);
      const int C = ringNode(k + 1, i);
      const int D = ringNode(k + 1, i + 1);

      tris.push_back( Poly_Triangle(A, B, D) );
      tris.push_back( Poly_Triangle(A, D, C) );
    }
  }

  // The caps at the extremities: without them the tube looks hollow whenever
  // the spheres of the extremity vertices are not displayed.
  const int startCenter = int( nodes.size() ) + 1;
  nodes.push_back( points[0] );
  //
  const int endCenter = int( nodes.size() ) + 1;
  nodes.push_back( points[nbStations - 1] );
  //
  for ( int i = 0; i < nU; ++i )
  {
    tris.push_back( Poly_Triangle( startCenter, ringNode(0, i + 1), ringNode(0, i) ) );
    //
    tris.push_back( Poly_Triangle( endCenter,
                                   ringNode(nbStations - 1, i),
                                   ringNode(nbStations - 1, i + 1) ) );
  }
}

//-----------------------------------------------------------------------------

Handle(Poly_Triangulation) asiAlgo_TolerantEnvelope::GetEnvelope() const
{
  if ( m_spheres.IsNull() )
    return m_tubes;
  //
  if ( m_tubes.IsNull() )
    return m_spheres;

  const int nbNodes1 = m_spheres->NbNodes(),     nbNodes2 = m_tubes->NbNodes();
  const int nbTris1  = m_spheres->NbTriangles(), nbTris2  = m_tubes->NbTriangles();

  Handle(Poly_Triangulation)
    result = new Poly_Triangulation(nbNodes1 + nbNodes2, nbTris1 + nbTris2, false);

  for ( int i = 1; i <= nbNodes1; ++i )
    result->SetNode( i, m_spheres->Node(i) );
  //
  for ( int i = 1; i <= nbNodes2; ++i )
    result->SetNode( nbNodes1 + i, m_tubes->Node(i) );

  for ( int i = 1; i <= nbTris1; ++i )
    result->SetTriangle( i, m_spheres->Triangle(i) );

  // The node indices of the tubes are shifted by the number of the nodes
  // occupied by the spheres.
  for ( int i = 1; i <= nbTris2; ++i )
  {
    int n1, n2, n3;
    m_tubes->Triangle(i).Get(n1, n2, n3);

    result->SetTriangle( nbTris1 + i,
                         Poly_Triangle(n1 + nbNodes1, n2 + nbNodes1, n3 + nbNodes1) );
  }

  return result;
}

//-----------------------------------------------------------------------------

Handle(Poly_Triangulation)
  asiAlgo_TolerantEnvelope::toTriangulation(const std::vector<gp_Pnt>&        nodes,
                                            const std::vector<Poly_Triangle>& tris) const
{
  if ( nodes.empty() || tris.empty() )
    return nullptr;

  const int nbNodes = int( nodes.size() );

  Handle(Poly_Triangulation)
    result = new Poly_Triangulation( nbNodes, int( tris.size() ), false );

  for ( int i = 0; i < nbNodes; ++i )
    result->SetNode(i + 1, nodes[i]);

  for ( int i = 0; i < int( tris.size() ); ++i )
  {
    int n1, n2, n3;
    tris[i].Get(n1, n2, n3);

    // The primitives are generated and not imported, so a node index out of
    // range can only come from a defect in the generators above. Better to
    // complain here than to let a corrupt mesh travel downstream.
    if ( n1 < 1 || n1 > nbNodes || n2 < 1 || n2 > nbNodes || n3 < 1 || n3 > nbNodes )
    {
      m_progress.SendLogMessage( LogErr(Normal) << "Triangle %1 refers to a node "
                                                   "index out of range [1, %2]."
                                                << (i + 1) << nbNodes );
      return nullptr;
    }

    result->SetTriangle(i + 1, tris[i]);
  }

  return result;
}
