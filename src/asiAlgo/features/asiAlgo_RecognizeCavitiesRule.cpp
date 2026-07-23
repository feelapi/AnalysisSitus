//-----------------------------------------------------------------------------
// Created on: 14 May 2021
//-----------------------------------------------------------------------------
// Copyright (c) 2016-present, Sergey Slyadnev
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
#include <asiAlgo_RecognizeCavitiesRule.h>

// Analysis Situs includes
#include <asiAlgo_FeatureAttrAdjacency.h>
#include <asiAlgo_FeatureAttrAngle.h>

// OpenCascade includes
#include <BRep_Builder.hxx>
#include <TopExp_Explorer.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <Bnd_Box2d.hxx>
#include <Geom2d_Line.hxx>

#undef COUT_DEBUG
#if defined COUT_DEBUG
  #pragma message("===== warning: COUT_DEBUG is enabled")
#endif

#undef DRAW_DEBUG
#if defined DRAW_DEBUG
  #pragma message("===== warning: DRAW_DEBUG is enabled")
#endif

namespace
{
  bool CollectEdgesBetweenVerticesCCW(const TopoDS_Wire&                                outerWire,
                                      const TopoDS_Face&                                face,
                                      const std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>& uvPoints,
                                      std::vector<std::vector<TopoDS_Edge>>&            outEdges)
  {
    if (outerWire.IsNull())
      return false;

    //
    std::vector<TopoDS_Edge> edges;
    //
    std::vector<gp_Pnt2d> startPoints;

    for (BRepTools_WireExplorer wexp(outerWire); wexp.More(); wexp.Next())
    {
      const TopoDS_Edge& edge = wexp.Current();
      TopoDS_Vertex v = wexp.CurrentVertex();
      double param = BRep_Tool::Parameter(v, edge, face);
      double f, l;
      Handle(Geom2d_Curve) c2d = BRep_Tool::CurveOnSurface(edge, face, f, l);
      gp_Pnt2d uv = c2d->Value(param);
      edges.push_back(edge);
      startPoints.push_back(uv);
    }

    const int n = static_cast<int>(edges.size());
    if (n == 0)
      return false;

    bool isRev = face.Orientation() == TopAbs_REVERSED;

    if (isRev)
    {
      std::vector<TopoDS_Edge> edgesLoc;
      for (int index = 0; index < (int)edges.size(); ++index)
      {
        edgesLoc.insert(edgesLoc.begin(), edges[index]);
      }
      edges = edgesLoc;

      std::vector<gp_Pnt2d> startPointsLoc;
      for (int index = 0; index < (int)startPoints.size(); ++index)
      {
        startPointsLoc.insert(startPointsLoc.begin(), startPoints[index]);
      }
      startPoints = startPointsLoc;
    }

    //
    auto findVertexIndex = [&](const gp_Pnt2d& uv) -> int
    {
      for (int i = 0; i < n; ++i)
        if (startPoints[i].IsEqual(uv, Precision::Confusion()))
          return i;
      return -1;
    };

    std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>::const_iterator itPs = uvPoints.cbegin();
    for (; itPs != uvPoints.cend(); ++itPs)
    {
      int startIdx = findVertexIndex(itPs->first);
      int endIdx = findVertexIndex(itPs->second);
      if (startIdx < 0 || endIdx < 0)
        return false;

      //
      if (startIdx == endIdx)
        return false;

      //
      auto isCCWReachable = [&](int from, int to) -> bool
      {
        if (from <= to)
          return true;
        else
          return true;
      };

      //
      std::vector<int> selectedIndices;
      int cur = startIdx;
      while (true)
      {
        selectedIndices.push_back(isRev ? (cur + 1) % n : cur);
        if (endIdx == 0)
        {
          if (cur == (n - 1))
            break;
        }
        else
        {
          if (cur == (endIdx - 1))
            break;
        }
        cur = (cur + 1) % n;
      }

      //
      std::vector<TopoDS_Edge> outEdgesLoc;
      for (int idx : selectedIndices)
        outEdgesLoc.push_back(edges[idx]);
      outEdges.push_back(outEdgesLoc);
    }

    return true;
  }

  //-----------------------------------------------------------------------------

  static TopoDS_Edge findEdgeByUV(const TopoDS_Face& face,
                                  const gp_Pnt2d&    uv1,
                                  const gp_Pnt2d&    uv2)
  {
    for (TopExp_Explorer exp(face, TopAbs_EDGE); exp.More(); exp.Next())
    {
      const TopoDS_Edge& edge = TopoDS::Edge(exp.Current());
      double f, l;
      Handle(Geom2d_Curve) pcurve = BRep_Tool::CurveOnSurface(edge, face, f, l);
      if (pcurve.IsNull()) continue;

      gp_Pnt2d pFirst = pcurve->Value(f);
      gp_Pnt2d pLast = pcurve->Value(l);

      if ((pFirst.IsEqual(uv1, Precision::Confusion()) && pLast.IsEqual(uv2, Precision::Confusion())) ||
        (pFirst.IsEqual(uv2, Precision::Confusion()) && pLast.IsEqual(uv1, Precision::Confusion())))
      {
        return edge;
      }
    }
    return TopoDS_Edge();
  }

  //-----------------------------------------------------------------------------

  static bool isEdge2DStraight(const TopoDS_Edge& edge,
                               const TopoDS_Face& face)
  {
    double f, l;
    Handle(Geom2d_Curve) pcurve = BRep_Tool::CurveOnSurface(edge, face, f, l);
    if (pcurve.IsNull()) return false;

    //
    return pcurve->IsKind(STANDARD_TYPE(Geom2d_Line));
  }

  //-----------------------------------------------------------------------------

  void filterNonStraightPairs2D(const TopoDS_Face&                          face,
                                const std::vector<gp_Pnt2d>&                chain1,
                                const std::vector<gp_Pnt2d>&                chain2,
                                std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>& out1,
                                std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>& out2)
  {
    out1.clear();
    out2.clear();
    if (chain1.size() < 2 || chain1.size() != chain2.size())
      return;

    for (size_t i = 0; i < chain1.size() - 1; ++i)
    {
      const gp_Pnt2d& p1a = chain1[i];
      const gp_Pnt2d& p1b = chain1[i + 1];
      const gp_Pnt2d& p2a = chain2[i];
      const gp_Pnt2d& p2b = chain2[i + 1];

      TopoDS_Edge edge1 = findEdgeByUV(face, p1a, p1b);
      TopoDS_Edge edge2 = findEdgeByUV(face, p2a, p2b);

      bool keep = true;

      //
      if (!edge1.IsNull() && !edge2.IsNull())
      {
        if (isEdge2DStraight(edge1, face) && isEdge2DStraight(edge2, face))
          keep = false;
      }

      if (keep)
      {
        out1.emplace_back(p1a, p1b);
        out2.emplace_back(p2a, p2b);
      }
    }
  }

    //! Checks if the passed `edges` all belongs to the outer wire.
  bool AreOnOuterWire(const TopTools_IndexedMapOfShape& edges,
                      const TopoDS_Wire&                outerWire,
                      const TopoDS_Face&                nFace)
  {
    TopTools_IndexedMapOfShape edgesOW; // Edges on outer wire.
    TopExp::MapShapes(outerWire, TopAbs_EDGE, edgesOW);

    Handle(Geom_SphericalSurface) sphereSurf;
    Handle(Geom_CylindricalSurface) cylSurf;
    if (asiAlgo_Utils::IsTypeOf<Geom_SphericalSurface>(nFace, sphereSurf) ||
        asiAlgo_Utils::IsTypeOf<Geom_CylindricalSurface>(nFace, cylSurf))
    {
      double umin = 0.0, umax = 0.0, vmin = 0.0, vmax = 0.0;
      BRepTools::UVBounds(nFace, umin, umax, vmin, vmax);

      if (std::abs(std::abs(umax - umin) - 2.0 * M_PI) < Precision::Confusion())
      {
        GeomAdaptor_Surface bas(BRep_Tool::Surface(nFace));
        const double uTol = bas.UResolution(Precision::Confusion());
        const double vTol = bas.VResolution(Precision::Confusion());
        const double uvtol = Max(uTol, vTol);

        // Collect edges on bounds
        std::vector<double> vUminVec;
        std::vector<double> vUmaxVec;
        for (TopExp_Explorer eexp(outerWire, TopAbs_EDGE); eexp.More(); eexp.Next())
        {
          const TopoDS_Edge& edgeOnWire = TopoDS::Edge(eexp.Current());
          double f, l;
          Handle(Geom2d_Curve) c2d = BRep_Tool::CurveOnSurface(edgeOnWire, nFace, f, l);

          if (c2d.IsNull())
          {
            continue;
          }

          gp_Pnt2d fPnt2d = c2d->Value(f);
          gp_Pnt2d lPnt2d = c2d->Value(l);

          if (std::abs(fPnt2d.X() - umin) < Precision::Confusion())
          {
            vUminVec.push_back(fPnt2d.Y());
          }
          else if (std::abs(fPnt2d.X() - umax) < Precision::Confusion())
          {
            vUmaxVec.push_back(fPnt2d.Y());
          }

          if (std::abs(lPnt2d.X() - umin) < Precision::Confusion())
          {
            vUminVec.push_back(lPnt2d.Y());
          }
          else if (std::abs(lPnt2d.X() - umax) < Precision::Confusion())
          {
            vUmaxVec.push_back(lPnt2d.Y());
          }
        }

        std::sort(vUminVec.begin(), vUminVec.end(), [](double a, double b) { return a > b; });
        std::unordered_set<double> set2(vUmaxVec.begin(), vUmaxVec.end());
        vUminVec.erase(
          std::remove_if(vUminVec.begin(), vUminVec.end(),
            [&](double val) { return set2.find(val) == set2.end(); }
          ),
          vUminVec.end()
        );

        std::vector<double> vUminVecLoc;
        for (int index = 0; (int)index < vUminVec.size(); index = index + 2)
        {
          vUminVecLoc.push_back(vUminVec[index]);
        }
        vUminVec = vUminVecLoc;

        if (vUminVec.size() >= 2)
        {

          std::vector<gp_Pnt2d> chain1;
          std::vector<gp_Pnt2d> chain2;

          for (int index = 0; (int)index < vUminVec.size(); ++index)
          {
            chain1.push_back(gp_Pnt2d(umin, vUminVec[index]));
            chain2.insert(chain2.begin(), gp_Pnt2d(umax, vUminVec[index]));
          }

          std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> out1;
          std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> out2;
          filterNonStraightPairs2D(nFace, chain1, chain2, out1, out2);
          std::vector<std::vector<TopoDS_Edge>> outEdges1;
          std::vector<std::vector<TopoDS_Edge>> outEdges2;
          if (CollectEdgesBetweenVerticesCCW(outerWire, nFace, out1, outEdges1) &&
              CollectEdgesBetweenVerticesCCW(outerWire, nFace, out2, outEdges2) &&
              outEdges1.size() == outEdges2.size())
          {
            for (int index = 0; (int)index < outEdges1.size(); ++index)
            {
              for (int index1 = 0; (int)index1 < outEdges1[index].size(); ++index1)
              {
                if (edgesOW.Contains(outEdges1[index][index1]))
                {
                  edgesOW.RemoveKey(outEdges1[index][index1]);
                }
              }
              for (int index1 = 0; (int)index1 < outEdges2[index].size(); ++index1)
              {
                if (edgesOW.Contains(outEdges2[index][index1]))
                {
                  edgesOW.RemoveKey(outEdges2[index][index1]);
                }
              }
            }
          }

        }

      }

    }


    // Check that all edges are on outer wire of neighbor.
    bool isOnOuter = true;
    //
    for ( TopTools_IndexedMapOfShape::Iterator eit(edges); eit.More(); eit.Next() )
    {
      if ( !edgesOW.Contains( eit.Value() ) )
      {
        isOnOuter = false;
        break;
      }
    }
    //
    if ( isOnOuter )
    {
      return true;
    }

    return false;
  }
}

//-----------------------------------------------------------------------------

// Defines maximum number of elements in the feature.
const static int MaxNumOfFeatureFaces = 100;

//-----------------------------------------------------------------------------

asiAlgo_RecognizeCavitiesRule::asiAlgo_RecognizeCavitiesRule(const Handle(asiAlgo_AAGIterator)& it,
                                                             const double                       maxSize,
                                                             ActAPI_ProgressEntry               progress,
                                                             ActAPI_PlotterEntry                plotter)
//
: asiAlgo_RecognitionRule (it, progress, plotter),
  m_fMaxSize              (maxSize)
{
  this->init();
}

//-----------------------------------------------------------------------------

bool asiAlgo_RecognizeCavitiesRule::recognize(TopTools_IndexedMapOfShape& featureFaces,
                                              asiAlgo_Feature&            featureIndices)
{
  // Get seed face and iterate over its internal wires.
  const int          sid      = m_it->GetFaceId();
  const TopoDS_Face& seedFace = m_it->GetGraph()->GetFace(sid);

  // Skip already recognized faces.
  if ( featureIndices.Contains(sid) )
    return true;

  const TopoDS_Wire* wirePtr   = m_mapFaceOuterWire.Seek(seedFace);
  const TopoDS_Wire  outerWire = ( wirePtr ) ? (*wirePtr)
                                             : asiAlgo_Utils::OuterWire(seedFace);

  std::vector<std::vector<TopoDS_Edge>> additionalWires;
  Handle(Geom_SphericalSurface) sphereSurf;
  Handle(Geom_CylindricalSurface) cylSurf;
  if (asiAlgo_Utils::IsTypeOf<Geom_SphericalSurface>(seedFace, sphereSurf) ||
      asiAlgo_Utils::IsTypeOf<Geom_CylindricalSurface>(seedFace, cylSurf))
  {
    double umin = 0.0, umax = 0.0, vmin = 0.0, vmax = 0.0;
    BRepTools::UVBounds(seedFace, umin, umax, vmin, vmax);

    if (std::abs(std::abs(umax - umin) - 2.0 * M_PI) < Precision::Confusion())
    {
      GeomAdaptor_Surface bas(BRep_Tool::Surface(seedFace));
      const double uTol = bas.UResolution(Precision::Confusion());
      const double vTol = bas.VResolution(Precision::Confusion());
      const double uvtol = Max(uTol, vTol);

      // Collect edges on bounds
      std::vector<double> vUminVec;
      std::vector<double> vUmaxVec;
      for (TopExp_Explorer eexp(outerWire, TopAbs_EDGE); eexp.More(); eexp.Next())
      {
        const TopoDS_Edge& edgeOnWire = TopoDS::Edge(eexp.Current());
        double f, l;
        Handle(Geom2d_Curve) c2d = BRep_Tool::CurveOnSurface(edgeOnWire, seedFace, f, l);

        if (c2d.IsNull())
        {
          continue;
        }

        gp_Pnt2d fPnt2d = c2d->Value(f);
        gp_Pnt2d lPnt2d = c2d->Value(l);

        if (std::abs(fPnt2d.X() - umin) < Precision::Confusion())
        {
          vUminVec.push_back(fPnt2d.Y());
        }
        else if (std::abs(fPnt2d.X() - umax) < Precision::Confusion())
        {
          vUmaxVec.push_back(fPnt2d.Y());
        }

        if (std::abs(lPnt2d.X() - umin) < Precision::Confusion())
        {
          vUminVec.push_back(lPnt2d.Y());
        }
        else if (std::abs(lPnt2d.X() - umax) < Precision::Confusion())
        {
          vUmaxVec.push_back(lPnt2d.Y());
        }
      }

      std::sort(vUminVec.begin(), vUminVec.end(), [](double a, double b) { return a > b; });
      std::unordered_set<double> set2(vUmaxVec.begin(), vUmaxVec.end());
      vUminVec.erase(
        std::remove_if(vUminVec.begin(), vUminVec.end(),
          [&](double val) { return set2.find(val) == set2.end(); }
        ),
        vUminVec.end()
      );

      std::vector<double> vUminVecLoc;
      for (int index = 0; (int)index < vUminVec.size(); index = index + 2)
      {
        vUminVecLoc.push_back(vUminVec[index]);
      }
      vUminVec = vUminVecLoc;

      if (vUminVec.size() >= 2)
      {

        std::vector<gp_Pnt2d> chain1;
        std::vector<gp_Pnt2d> chain2;

        for (int index = 0; (int)index < vUminVec.size(); ++index)
        {
          chain1.push_back(gp_Pnt2d(umin, vUminVec[index]));
          chain2.insert(chain2.begin(), gp_Pnt2d(umax, vUminVec[index]));
        }

        std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> out1;
        std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> out2;
        filterNonStraightPairs2D(seedFace, chain1, chain2, out1, out2);
        std::vector<std::vector<TopoDS_Edge>> outEdges1;
        std::vector<std::vector<TopoDS_Edge>> outEdges2;
        if (CollectEdgesBetweenVerticesCCW(outerWire, seedFace, out1, outEdges1) &&
            CollectEdgesBetweenVerticesCCW(outerWire, seedFace, out2, outEdges2) &&
            outEdges1.size() == outEdges2.size())
        {
          std::vector<TopoDS_Edge> edges;
          for (int index = 0; (int)index < outEdges1.size(); ++index)
          {
            for (int index1 = 0; (int)index1 < outEdges1[index].size(); ++index1)
            {
              edges.push_back(outEdges1[index][index1]);
            }
            for (int index1 = 0; (int)index1 < outEdges2[index].size(); ++index1)
            {
              edges.push_back(outEdges2[index][index1]);
            }
          }
          if (!edges.empty())
          {
            additionalWires.push_back(edges);
          }
        }

      }

    }

  }

  for (TopExp_Explorer wexp(seedFace, TopAbs_WIRE); wexp.More(); wexp.Next())
  {
    const TopoDS_Wire& wire = TopoDS::Wire(wexp.Current());
    //
    if (wire.IsPartner(outerWire))
      continue;

    std::vector<TopoDS_Edge> edges;
    for (TopExp_Explorer eexp(wire, TopAbs_EDGE); eexp.More(); eexp.Next())
    {
      const TopoDS_Edge& edgeOnWire = TopoDS::Edge(eexp.Current());
      edges.push_back(edgeOnWire);
    }
    if (!edges.empty())
    {
      additionalWires.push_back(edges);
    }
  }

  // Explore inner wires.
  for (int index = 0; index < (int)additionalWires.size(); ++index)
  {

    /* Here we work with inner wires only */

    if ( !this->isConvexVec(sid, additionalWires[index]) )
      continue;

    TopTools_IndexedMapOfShape foundFaces;
    asiAlgo_Feature            foundIds;

    /* Try to complete the candidate cavity feature by recursive propagation */
    {
      if (additionalWires[index].empty())
      {
        continue;
      }

      const TopoDS_Edge& anyEdge = TopoDS::Edge(additionalWires[index][0]);

      const asiAlgo_Feature&
        nids = m_it->GetGraph()->GetNeighborsThru(sid, anyEdge);

      bool isOk = true;
      this->propagate(sid, nids, foundFaces, foundIds, isOk);

      if ( !isOk )
        continue; // Finishing face does not have convex adjacency on the inner wire.
    }

    // Check that feature is found.
    if ( (foundIds.Extent() > MaxNumOfFeatureFaces) || !foundIds.Extent() )
    {
      continue; // Protection from incomplete and incorrect features.
    }

    // Check that we do not detect the full solid as a "feature".
    if ( !this->isNotEntireShape(foundFaces, foundIds) )
      continue;

    // Check feature size.
    if ( !this->isSizeOk(foundFaces) )
      continue;

    // Compose the result.
    if ( foundFaces.Size() )
    {
      for ( TopTools_IndexedMapOfShape::Iterator fit(foundFaces); fit.More(); fit.Next() )
        featureFaces.Add( fit.Value() );

      for ( asiAlgo_Feature::Iterator fit(foundIds); fit.More(); fit.Next())
        featureIndices.Add( fit.Key() );
    }
  }

  return true;
}

//-----------------------------------------------------------------------------

void asiAlgo_RecognizeCavitiesRule::init()
{
  // Fill map of faces vs their outer wires.
  Handle(asiAlgo_AAGRandomIterator)
    it = new asiAlgo_AAGRandomIterator( m_it->GetGraph() );
  //
  for ( ; it->More(); it->Next() )
  {
    const int          faceId    = it->GetFaceId();
    const TopoDS_Face& face      = m_it->GetGraph()->GetFace(faceId);
    TopoDS_Wire        outerWire = asiAlgo_Utils::OuterWire(face);

    m_mapFaceOuterWire.Bind(face, outerWire);
  }
}

//-----------------------------------------------------------------------------

void asiAlgo_RecognizeCavitiesRule::propagate(const int                   startId,
                                              const asiAlgo_Feature&      seedIds,
                                              TopTools_IndexedMapOfShape& featureFaces,
                                              asiAlgo_Feature&            featureIndices,
                                              bool&                       isOk)
{
  asiAlgo_Feature nextIterIds;

  for ( asiAlgo_Feature::Iterator sit(seedIds); sit.More(); sit.Next() )
  {
    const int fid = sit.Key();

    featureFaces  .Add( m_it->GetGraph()->GetFace(fid) );
    featureIndices.Add(fid);

    // Iterate over neighbors and find new candidates for the recursive call.
    const asiAlgo_Feature&
      nids = m_it->GetGraph()->GetNeighbors(fid);
    //
    for ( asiAlgo_Feature::Iterator nit(nids); nit.More(); nit.Next() )
    {
      const int          nid   = nit.Key();
      const TopoDS_Face& nFace = m_it->GetGraph()->GetFace(nid);

      asiAlgo_AAG::t_arc arc(fid, nid);

      // Connecting edges.
      Handle(asiAlgo_FeatureAttrAdjacency)
        adjacencyEdges = m_it->GetGraph()->ATTR_ARC<asiAlgo_FeatureAttrAdjacency>(arc);

      TopTools_IndexedMapOfShape edges;
      adjacencyEdges->GetEdges(edges);

      // Check that we are not getting back to the seed face via its outer wire.
      // Such a transition would mean that our feature badly propagates over the
      // surface of the model, e.g. like in `recognize-cavities/A34.tcl` for
      // the `start` face 1 and `fid` 22.
      if ( nid == startId )
      {
        const TopoDS_Wire* wirePtr   = m_mapFaceOuterWire.Seek(nFace);
        const TopoDS_Wire  outerWire = ( wirePtr ) ? (*wirePtr)
                                                   : asiAlgo_Utils::CacheOuterWire( nid, m_it->GetGraph() );
        //
        if ( ::AreOnOuterWire(edges, outerWire, nFace) )
        {
          isOk = false;
          return;
        }
      }

      if ( (startId == nid) || seedIds.Contains(nid) )
        continue; // Do not look back.

      if ( featureIndices.Contains(nid) )
        continue; // Skip checked.

      if ( nextIterIds.Contains(nid) )
        continue; // Skip faces that will be checked later on recursively.

      const TopoDS_Wire* wirePtr   = m_mapFaceOuterWire.Seek(nFace);
      const TopoDS_Wire  outerWire = ( wirePtr ) ? (*wirePtr)
                                                 : asiAlgo_Utils::OuterWire(nFace);

      // Check if the edges are all included to the outer wire of neighbor.
      if (::AreOnOuterWire(edges, outerWire, nFace))
      {
        nextIterIds.Add(nid);
      }
      else
      {
        // We in internal wire. Arc in AAG should have Convex type.
        Handle(asiAlgo_FeatureAttrAngle)
          angAttr = m_it->GetGraph()->ATTR_ARC<asiAlgo_FeatureAttrAngle>(asiAlgo_AAG::t_arc(fid, nid));

        if (!asiAlgo_FeatureAngle::IsConvex(angAttr->GetAngleType()))
          isOk = false;
      }
    }
  }

  if ( (nextIterIds.Extent() != 0) &&
       (featureIndices.Extent() < MaxNumOfFeatureFaces) ) // Protection from infinite recursion.
  {
    // Continue recursively.
    this->propagate(startId, nextIterIds, featureFaces, featureIndices, isOk);
  }
}

//-----------------------------------------------------------------------------

bool asiAlgo_RecognizeCavitiesRule::isConvex(const int          fid,
                                             const TopoDS_Wire& wire)
{
  bool isConvex = true;

  for ( TopExp_Explorer eexp(wire, TopAbs_EDGE); eexp.More() && isConvex; eexp.Next() )
  {
    const TopoDS_Edge& edgeOnWire = TopoDS::Edge( eexp.Current() );

    // Check that starting inner wire have convex adjacency.
    // Iterate over adjacent faces and check their convexity.
    const asiAlgo_Feature&
      nids = m_it->GetGraph()->GetNeighborsThru(fid, edgeOnWire);
    //
    for ( asiAlgo_Feature::Iterator nit(nids); nit.More(); nit.Next() )
    {
      const int nid = nit.Key();

      asiAlgo_AAG::t_arc arc(fid, nid);

      // Check the dihedral angle.
      Handle(asiAlgo_FeatureAttrAngle)
        angAttr = m_it->GetGraph()->ATTR_ARC<asiAlgo_FeatureAttrAngle>(arc);
      //
      if ( !asiAlgo_FeatureAngle::IsConvex( angAttr->GetAngleType() ) )
      {
        isConvex = false;
        break;
      }
    }
  }

  return isConvex;
}

//-----------------------------------------------------------------------------

bool asiAlgo_RecognizeCavitiesRule::isConvexVec(const int                       fid,
                                                const std::vector<TopoDS_Edge>& wire)
{
  bool isConvex = true;

  for (int index1 = 0; index1 < (int)wire.size(); ++index1)
  {
    const TopoDS_Edge& edgeOnWire = TopoDS::Edge(wire[index1]);

    // Check that starting inner wire have convex adjacency.
    // Iterate over adjacent faces and check their convexity.
    const asiAlgo_Feature&
      nids = m_it->GetGraph()->GetNeighborsThru(fid, edgeOnWire);
    //
    for ( asiAlgo_Feature::Iterator nit(nids); nit.More(); nit.Next() )
    {
      const int nid = nit.Key();

      asiAlgo_AAG::t_arc arc(fid, nid);

      // Check the dihedral angle.
      Handle(asiAlgo_FeatureAttrAngle)
        angAttr = m_it->GetGraph()->ATTR_ARC<asiAlgo_FeatureAttrAngle>(arc);
      //
      if ( !asiAlgo_FeatureAngle::IsConvex( angAttr->GetAngleType() ) )
      {
        isConvex = false;
        break;
      }
    }
  }

  return isConvex;
}

//-----------------------------------------------------------------------------

bool asiAlgo_RecognizeCavitiesRule::isNotEntireShape(const TopTools_IndexedMapOfShape& newFeatureFaces,
                                                     const asiAlgo_Feature&            newFeatureIndices)
{
  const TopTools_IndexedMapOfShape&
    allFaces = m_it->GetGraph()->GetMapOfFaces();

  // Check that not full solid is found.
  if ( allFaces.Size() != (newFeatureIndices.Extent() + 1) )
    return true; // Full part except base face is found.

  bool allFacesFound = true;

  // Check feature faces.
  for ( TopTools_IndexedMapOfShape::Iterator fit(newFeatureFaces); fit.More(); fit.Next() )
  {
    if ( !allFaces.Contains( fit.Value() ) )
    {
      allFacesFound = false;
      break;
    }
  }

  return !allFacesFound;
}

//-----------------------------------------------------------------------------

bool asiAlgo_RecognizeCavitiesRule::isSizeOk(const TopTools_IndexedMapOfShape& newFeatureFaces)
{
  if ( Precision::IsInfinite(m_fMaxSize) || ( Abs(m_fMaxSize) < gp::Resolution() ) )
    return true; // Early exit when maximal size is not set.

  // Iterate over faces and check the size criteria.
  TopoDS_Compound comp;
  BRep_Builder builder; builder.MakeCompound(comp);
  TopTools_IndexedMapOfShape::Iterator facesIter(newFeatureFaces);
  //
  for ( ; facesIter.More(); facesIter.Next() )
    builder.Add( comp, facesIter.Value() );

  double xMin, yMin, zMin, xMax, yMax, zMax;
  asiAlgo_Utils::Bounds(comp, xMin, yMin, zMin, xMax, yMax, zMax, 0., false);

  const double dim[3] = { Abs(xMax - xMin), Abs(yMax - yMin), Abs(zMax - zMin) };

  gp_Pnt pntMin(xMin, yMin, zMin);
  gp_Pnt pntMax(xMax, yMax, zMax);
  //
  const double size = Max( dim[0], Max(dim[1], dim[2]) );

  if ( size - m_fMaxSize > Precision::Confusion() )
    return false;

  return true;
}
