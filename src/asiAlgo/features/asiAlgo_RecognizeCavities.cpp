//-----------------------------------------------------------------------------
// Created on: 14 May 2020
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
#include <asiAlgo_RecognizeCavities.h>

// asiAlgo includes
#include <asiAlgo_RecognizeCavitiesRule.h>

// Analysis Situs includes
#include <asiAlgo_AAG.h>
#include <asiAlgo_AAGIterator.h>
#include <asiAlgo_FeatureAttrAngle.h>

// OpenCascade includes
#include <BndLib_Add2dCurve.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <Bnd_Box2d.hxx>
#include <Geom2d_Line.hxx>
#include <TopExp_Explorer.hxx>
#include <ShapeAnalysis_FreeBounds.hxx>

// STL includes
#include <functional>
#include <vector>
#include <algorithm>
#include <unordered_set>

#undef COUT_DEBUG
#if defined COUT_DEBUG
  #pragma message("===== warning: COUT_DEBUG is enabled")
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
}

//-----------------------------------------------------------------------------

asiAlgo_RecognizeCavities::asiAlgo_RecognizeCavities(const TopoDS_Shape&  shape,
                                                     ActAPI_ProgressEntry progress,
                                                     ActAPI_PlotterEntry  plotter)
//
: asiAlgo_Recognizer ( shape, nullptr, progress, plotter ),
  m_fMaxSize         ( Precision::Infinite() )
{}

//-----------------------------------------------------------------------------

asiAlgo_RecognizeCavities::asiAlgo_RecognizeCavities(const Handle(asiAlgo_AAG)& aag,
                                                     ActAPI_ProgressEntry       progress,
                                                     ActAPI_PlotterEntry        plotter)
//
: asiAlgo_Recognizer ( aag, progress, plotter ),
  m_fMaxSize         ( Precision::Infinite() )
{}

//-----------------------------------------------------------------------------

void asiAlgo_RecognizeCavities::SetMaxSize(const double maxSize)
{
  m_fMaxSize = maxSize;
}

//-----------------------------------------------------------------------------

double asiAlgo_RecognizeCavities::GetMaxSize() const
{
  return m_fMaxSize;
}

//-----------------------------------------------------------------------------

const asiAlgo_RecognizeCavities::t_cavities&
  asiAlgo_RecognizeCavities::GetCavities() const
{
  return m_cavities;
}

//-----------------------------------------------------------------------------

bool asiAlgo_RecognizeCavities::Perform()
{
  // Clean up the result.
  m_result.faces.Clear();
  m_result.ids.Clear();

  /* ====================
   *  Stage 1: build AAG
   * ==================== */

  // Build AAG if not available.
  if ( m_aag.IsNull() )
  {
#if defined COUT_DEBUG
    TIMER_NEW
    TIMER_GO
#endif

    m_aag = new asiAlgo_AAG(m_master, false);

#if defined COUT_DEBUG
    TIMER_FINISH
    TIMER_COUT_RESULT_MSG("Construct AAG")
#endif
  }

  /* ===========================
   *  Stage 2: recognition loop
   * =========================== */

#if defined COUT_DEBUG
  TIMER_NEW
  TIMER_GO
#endif

  // Find promising seed faces to start recognition from.
  asiAlgo_Feature seeds, traversed;
  this->findSeeds(seeds);
  //
  Handle(asiAlgo_AAGSetIterator)
    sit = new asiAlgo_AAGSetIterator(m_aag, seeds);

  // Recognize in a loop having the rule as a cursor.
  Handle(asiAlgo_RecognizeCavitiesRule)
    rule = new asiAlgo_RecognizeCavitiesRule(sit,
                                             m_fMaxSize,
                                             m_progress,
                                             m_plotter);
  //
  for ( ; sit->More(); sit->Next() )
  {
    // Recognizer iterates some faces internally. We don't want to
    // use such faces as seeds, so we skip them here.
    if ( traversed.Contains( sit->GetFaceId() ) )
      continue;

    // Attempt to recognize locally.
    if ( rule->Recognize(m_result.faces, m_result.ids) )
    {
      // Pick up those faces iterated by the recognizer and exclude them
      // from the list to iterate.
      traversed.Unite( rule->JustTraversed() );
    }

    // The recognition process might have been cancelled, so let's check
    // it here in return just in case.
    if ( m_progress.IsCancelling() )
    {
      return false;
    }
  }

  // Initialize cavities.
  this->collectCavities();

#if defined COUT_DEBUG
  TIMER_FINISH
  TIMER_COUT_RESULT_MSG("Cavity recognition")
#endif

  return true; // Success.
}

//-----------------------------------------------------------------------------

void asiAlgo_RecognizeCavities::findSeeds(asiAlgo_Feature& seeds)
{
  seeds.Clear();

  // Iterate in random order.
  Handle(asiAlgo_AAGRandomIterator)
    it = new asiAlgo_AAGRandomIterator(m_aag);
  //
  asiAlgo_Feature traversed;
  //
  for ( ; it->More(); it->Next() )
  {
    const int fid = it->GetFaceId();
    //
    if ( traversed.Contains(fid) )
      continue;

    const TopoDS_Face& face = m_aag->GetFace(fid);

    // Loop over the inner wires.
    const TopoDS_Wire& outerWire = asiAlgo_Utils::OuterWire(face);

    std::vector<std::vector<TopoDS_Edge>> additionalWires;
    Handle(Geom_SphericalSurface) sphereSurf;
    Handle(Geom_CylindricalSurface) cylSurf;
    if (asiAlgo_Utils::IsTypeOf<Geom_SphericalSurface>(face, sphereSurf) ||
        asiAlgo_Utils::IsTypeOf<Geom_CylindricalSurface>(face, cylSurf))
    {
      double umin = 0.0, umax = 0.0, vmin = 0.0, vmax = 0.0;
      BRepTools::UVBounds(face, umin, umax, vmin, vmax);

      if (std::abs(std::abs(umax - umin) - 2.0 * M_PI) < Precision::Confusion())
      {
        GeomAdaptor_Surface bas(BRep_Tool::Surface(face));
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
          Handle(Geom2d_Curve) c2d = BRep_Tool::CurveOnSurface(edgeOnWire, face, f, l);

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
          filterNonStraightPairs2D(face, chain1, chain2, out1, out2);
          std::vector<std::vector<TopoDS_Edge>> outEdges1;
          std::vector<std::vector<TopoDS_Edge>> outEdges2;
          if (CollectEdgesBetweenVerticesCCW(outerWire, face, out1, outEdges1) &&
              CollectEdgesBetweenVerticesCCW(outerWire, face, out2, outEdges2) &&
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
    //
    for (TopExp_Explorer wexp(face, TopAbs_WIRE); wexp.More(); wexp.Next())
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

    for (int index = 0; index < (int)additionalWires.size(); ++index)
    {
      /* The following code is dealing with inner contours only */

      bool isConvexOnly = true;
      asiAlgo_Feature nids;

      // Loop over the inner edges to check vexity.
      for (int index1 = 0; index1 < (int)additionalWires[index].size(); ++index1)
      {
        const TopoDS_Edge& edgeOnWire = TopoDS::Edge(additionalWires[index][index1]);

        // Get neighbors across the current edge.
        const asiAlgo_Feature&
          edgeNids = m_aag->GetNeighborsThru(fid, edgeOnWire);
        //
        if ( !edgeNids.Extent() ) // Protection, just in case.
        {
          isConvexOnly = false;
          break;
        }

        // All neighbors have to be convex-adjacent to the base face.
        for ( asiAlgo_Feature::Iterator nit(edgeNids); nit.More(); nit.Next() )
        {
          const int nid = nit.Key();

          asiAlgo_AAG::t_arc arc(fid, nid);

          // Get angle to check for vexity.
          Handle(asiAlgo_FeatureAttrAngle)
            attrAngle = m_aag->ATTR_ARC<asiAlgo_FeatureAttrAngle>(arc);
          //
          if ( attrAngle.IsNull() )
            continue;

          // Check vexity.
          if ( !asiAlgo_FeatureAngle::IsConvex( attrAngle->GetAngleType() ) )
          {
            isConvexOnly = false;
            break;
          }
        }

        // Add to the collection of traversed faces.
        nids.Unite(edgeNids);
      }

      // If all inner wires are convex, take current face as another seed.
      if ( isConvexOnly )
      {
        traversed.Unite(nids);
        seeds.Add(fid);
      }
    }
  }
}

//-----------------------------------------------------------------------------

void asiAlgo_RecognizeCavities::collectCavities()
{
  std::vector<asiAlgo_Feature> ccomps;

  m_aag->PushSubgraph(m_result.ids);
  {
    m_aag->GetConnectedComponents(ccomps);
  }
  m_aag->PopSubgraph();

  for ( const auto& ccomp : ccomps )
  {
    asiAlgo_Feature bases;

    // Collect neighbor faces that are not cavities. These would be the bases.
    for ( asiAlgo_Feature::Iterator fit(ccomp); fit.More(); fit.Next() )
    {
      const int fid = fit.Key();

      // Collect base faces by traversing all the neighbors.
      const asiAlgo_Feature& nids = m_aag->GetNeighbors(fid);
      //
      for ( asiAlgo_Feature::Iterator nit(nids); nit.More(); nit.Next() )
      {
        const int nid = nit.Key();

        // Skip feature faces.
        if ( m_result.ids.Contains(nid) || bases.Contains(nid) )
          continue;

        bases.Add(nid);
      }
    } // by connected components

    // Add to the result.
    m_cavities.push_back({ccomp, bases});
  }
}
