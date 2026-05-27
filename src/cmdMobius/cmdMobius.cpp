//-----------------------------------------------------------------------------
// Created on: 17 September 2020
//-----------------------------------------------------------------------------
// Copyright (c) 2020-present, Sergey Slyadnev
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

// cmdMobius includes
#include <algorithm>
#include <cmdMobius_Mesh.h>

// asiEngine includes
#include <asiEngine_IV.h>
#include <asiEngine_Part.h>
#include <asiEngine_Tessellation.h>
#include <asiEngine_Triangulation.h>

// asiAlgo includes
#include <asiAlgo_ConvertCurve.h>
#include <asiAlgo_IntersectMeshMesh.h>
#include <asiAlgo_MeshComputeNorms.h>
#include <asiAlgo_MeshConvert.h>
#include <asiAlgo_MeshExtractPortion.h>
#include <asiAlgo_MeshGen.h>
#include <asiAlgo_MeshMerge.h>
#include <asiAlgo_MeshOrient.h>
#include <asiAlgo_MeshSmooth.h>
#include <asiAlgo_PolygonAnimateNFP.h>
#include <asiAlgo_PolygonConvexNFP.h>
#include <asiAlgo_PolygonDecompNFP.h>
#include <asiAlgo_PolygonCollide.h>
#include <asiAlgo_PolygonDecompose.h>
#include <asiAlgo_RTCD.h>
#include <asiAlgo_Timer.h>

// asiData includes
#include <asiData_IVTessItemNode.h>
#include <asiData_IVTopoItemNode.h>

// asiTcl includes
#include <asiTcl_PluginMacro.h>

#ifdef USE_MOBIUS
  #include <mobius/cascade.h>
  #include <mobius/cascade_Triangulation.h>
  #include <mobius/geom_PolygonPart.h>
  #include <mobius/poly_Mesh.h>
  #include <mobius/poly_SurfAdapter.h>

  using namespace mobius;
#endif

// OpenCascade includes
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <ElSLib.hxx>
#include <gp_Pln.hxx>
#include <Intf_InterferencePolygon2d.hxx>
#include <Intf_Polygon2d.hxx>
#include <TopExp_Explorer.hxx>

#define SimplificationDist 1.

using namespace asiAlgo;

typedef std::unordered_set<int> t_domain;

namespace
{
  //! Returns the face selected either interactively or by the passed
  //! `faceKey` keyword.
  TopoDS_Face
    GetSelectedFace(const Handle(asiTcl_Interp)& interp,
                    const std::string&           faceKey,
                    int                          argc,
                    const char**                 argv)
  {
    Handle(asiEngine_Model)
      M = Handle(asiEngine_Model)::DownCast( interp->GetModel() );

    Handle(asiAlgo_AAG) G = M->GetPartNode()->GetAAG();
    //
    if ( G.IsNull() )
    {
      interp->GetProgress().SendLogMessage(LogErr(Normal) << "Part's AAG is null.");
      return TopoDS_Face();
    }

    // Access selected faces (if any).
    asiAlgo_Feature selected;
    //
    asiEngine_Part partApi(M, (cmdMobius::cf && cmdMobius::cf->ViewerPart) ? cmdMobius::cf->ViewerPart->PrsMgr()
                                                                           : nullptr);
    //
    if ( !cmdMobius::cf.IsNull() )
    {
      partApi.GetHighlightedFaces(selected);
    }

    int selectedFid = 0;
    TCollection_AsciiString fidStr;
    if ( interp->GetKeyValue(argc, argv, faceKey, fidStr) )
    {
      selectedFid = fidStr.IntegerValue();
    }

    if ( selectedFid >= 1 )
    {
      selected.Add(selectedFid);
    }

    if ( !(selected.Extent() == 1) )
    {
      return TopoDS_Face();
    }

    const TopoDS_Face& face = G->GetFace( selected.GetMinimalMapped() );

    return face;
  }

  //! Converts the 1-st face of the active part to a planar polygon.
  t_ptr<geom_Polygon>
    ConvertFaceToPolygon(const TopoDS_Face&   face,
                         ActAPI_ProgressEntry progress)
  {
    // Only planar faces are supported.
    Handle(Geom_Plane) plane;
    //
    if ( !asiAlgo_Utils::IsPlanar(face, plane, false) )
    {
      progress.SendLogMessage(LogErr(Normal) << "The target face should be planar.");
      return TCL_ERROR;
    }

    // Find out which wire is the outer one.
    TopoDS_Wire ow = asiAlgo_Utils::ComputeOuterWire(face);

    TopoDS_Wire polyWire;
    asiAlgo_ConvertCurve::Convert2Polyline(ow, polyWire);

    // Construct a new polygon.
    t_ptr<geom_Polygon> mbPolygon = new geom_Polygon;

    // Turn the polygonal wire into a Mobius polygon.
    for ( BRepTools_WireExplorer wexp(polyWire); wexp.More(); wexp.Next() )
    {
      const TopoDS_Vertex& V = wexp.CurrentVertex();
      gp_Pnt               P = BRep_Tool::Pnt(V);

      // Project `P` onto a plane.
      double u, v;
      gp_Pln pln = plane->Pln();
      ElSLib::Parameters(pln, P, u, v);

      // Populate the polygon.
      mbPolygon->AddPole( t_uv(u, v) );
    }

    return mbPolygon;
  }

  //! The derived polygon class.
  class SimplePolygon : public Intf_Polygon2d
  {
  public:

    //! Ctor with initializer list.
    SimplePolygon(const std::initializer_list<std::pair<double, double>>& poles)
    {
      for ( const auto& P : poles )
      {
        gp_Pnt2d P2d(P.first, P.second);

        m_poles.push_back( gp_Pnt2d(P.first, P.second) );

        // One thing which is pretty inconvenient is the necessity to
        // update the AABB of a polygon manually. If you forget doing that,
        // the intersection check will return nothing.
        myBox.Add(P2d);
      }
    }

  public:

    //! Returns the tolerance of the polygon.
    virtual double DeflectionOverEstimation() const
    {
      return Precision::Confusion();
    }

    //! Returns the number of segments in the polyline.
    virtual int NbSegments() const
    {
      return int( m_poles.size() - 1 );
    }

    //! Returns the points of the segment <index> in the Polygon.
    virtual void Segment(const int index, gp_Pnt2d& beg, gp_Pnt2d& end) const
    {
      beg = m_poles[index - 1];
      end = m_poles[index];
    }

  protected:

    std::vector<gp_Pnt2d> m_poles;

  };

  //! Composes the index domain for all planar faces in the active part.
  //! \return planar domain.
  t_domain ComposePlanarDomain()
  {
    // Compose the domain of planar faces only.
    t_domain            planarDomain;
    Handle(asiAlgo_AAG) aag = cmdMobius::model->GetPartNode()->GetAAG();
    //
    if ( !aag.IsNull() )
    {
      const TopTools_IndexedMapOfShape& allFaces = aag->GetMapOfFaces();
      //
      for ( int fid = 1; fid <= allFaces.Extent(); ++fid )
      {
        if ( asiAlgo_Utils::IsPlanar( aag->GetFace(fid), false ) )
          planarDomain.insert(fid);
      }
    }

    return planarDomain;
  }

#if defined USE_MOBIUS
  //! Returns the mesh to work with. It can be either the named mesh from a
  //! Tcl variable or the persistent mesh from the data model.
  //! \param[in] interp the Tcl interpreter.
  //! \param[in] argc   the number of arguments.
  //! \param[in] argv   the argument string.
  //! \return the mesh to work with.
  t_ptr<t_mesh> GetActiveMesh(const Handle(asiTcl_Interp)& /*interp*/,
                              int                          /*argc*/,
                              const char**                 /*argv*/)
  {
    // Make a copy to assure that we do not modify the persistent data
    // directly as otherwise undo/redo will be buggy.
    t_ptr<t_mesh>
      mesh = cmdMobius::model->GetTriangulationNode()->GetTriangulation()->DeepCopy();

    return mesh;
  }

  void DrawLinks(const std::vector<poly_EdgeHandle>& innerEdges,
                 const std::vector<poly_EdgeHandle>& bndEdges,
                 const t_ptr<t_mesh>&                mesh,
                 const t_ptr<t_plane>&               pln,
                 ActAPI_PlotterEntry                 plotter)
  {
    for ( auto eh : innerEdges )
    {
      poly_Edge edge;
      if ( !mesh->GetEdge(eh, edge) ) continue;

      t_xyz edgeVertices[2];
      if ( !mesh->GetVertex(edge.hVertices[0], edgeVertices[0]) ) continue;
      if ( !mesh->GetVertex(edge.hVertices[1], edgeVertices[1]) ) continue;

      t_uv edgeUVs[2];
      pln->InvertPoint(edgeVertices[0], edgeUVs[0]);
      pln->InvertPoint(edgeVertices[1], edgeUVs[1]);

      plotter.DRAW_LINK( cascade::GetOpenCascadePnt2d(edgeUVs[0]), cascade::GetOpenCascadePnt2d(edgeUVs[1]), Color_Yellow, "link" );
    }

    for ( auto eh : bndEdges )
    {
      poly_Edge edge;
      if ( !mesh->GetEdge(eh, edge) ) continue;

      t_xyz edgeVertices[2];
      if ( !mesh->GetVertex(edge.hVertices[0], edgeVertices[0]) ) continue;
      if ( !mesh->GetVertex(edge.hVertices[1], edgeVertices[1]) ) continue;

      t_uv edgeUVs[2];
      pln->InvertPoint(edgeVertices[0], edgeUVs[0]);
      pln->InvertPoint(edgeVertices[1], edgeUVs[1]);

      plotter.DRAW_LINK( cascade::GetOpenCascadePnt2d(edgeUVs[0]), cascade::GetOpenCascadePnt2d(edgeUVs[1]), Color_Green, "link" );
    }
  }

  bool HasIntersections(const poly_EdgeHandle eh0,
                        const poly_EdgeHandle eh1,
                        const t_ptr<t_mesh>&  mesh,
                        const t_ptr<t_plane>& pln,
                        ActAPI_ProgressEntry  progress,
                        ActAPI_PlotterEntry   plotter)
  {
    poly_Edge edges[2];
    if ( !mesh->GetEdge(eh0, edges[0]) ) return false;
    if ( !mesh->GetEdge(eh1, edges[1]) ) return false;

    t_xyz edge0Vertices[2], edge1Vertices[2];
    if ( !mesh->GetVertex(edges[0].hVertices[0], edge0Vertices[0]) ) return false;
    if ( !mesh->GetVertex(edges[0].hVertices[1], edge0Vertices[1]) ) return false;
    if ( !mesh->GetVertex(edges[1].hVertices[0], edge1Vertices[0]) ) return false;
    if ( !mesh->GetVertex(edges[1].hVertices[1], edge1Vertices[1]) ) return false;

    t_uv edge0UVs[2], edge1UVs[2];
    pln->InvertPoint(edge0Vertices[0], edge0UVs[0]);
    pln->InvertPoint(edge0Vertices[1], edge0UVs[1]);
    pln->InvertPoint(edge1Vertices[0], edge1UVs[0]);
    pln->InvertPoint(edge1Vertices[1], edge1UVs[1]);

    SimplePolygon poly0 = { {edge0UVs[0].U(), edge0UVs[0].V()}, {edge0UVs[1].U(), edge0UVs[1].V()} };
    SimplePolygon poly1 = { {edge1UVs[0].U(), edge1UVs[0].V()}, {edge1UVs[1].U(), edge1UVs[1].V()} };

    Intf_InterferencePolygon2d algo(poly0, poly1);
    const int numPts = algo.NbSectionPoints();

    int numInters = 0;
    for ( int isol = 1; isol <= numPts; ++isol )
    {
      const double p[2] = { algo.PntValue(isol).ParamOnFirst(),
                            algo.PntValue(isol).ParamOnSecond() };

      if ( ( (p[0] > 0) && (p[0] < 1) ) || ( (p[1] > 0) && (p[1] < 1) ) )
      {
        gp_Pnt P = algo.PntValue(isol).Pnt();
        progress.SendLogMessage(LogNotice(Normal) << "Intersection p[0] = %1." << p[0]);
        progress.SendLogMessage(LogNotice(Normal) << "Intersection p[1] = %1." << p[1]);
        plotter.DRAW_POINT( gp_Pnt2d( P.X(), P.Y() ), Color_Red, "intersection" );
        numInters++;

        plotter.DRAW_LINK( cascade::GetOpenCascadePnt(edge0Vertices[0]), cascade::GetOpenCascadePnt(edge0Vertices[1]), Color_Red, "interLink" );
        plotter.DRAW_LINK( cascade::GetOpenCascadePnt(edge1Vertices[0]), cascade::GetOpenCascadePnt(edge1Vertices[1]), Color_Red, "interLink" );
      }
    }

    return numInters > 0;
  }

  class SurfAdapter : public poly_SurfAdapter
  {
  public:

    SurfAdapter(const Handle(asiAlgo_AAG)&     aag,
                const std::unordered_set<int>& domain)
    {
      m_aag    = aag;
      m_domain = domain;

      for ( auto tag : domain )
      {
        const TopoDS_Face& face = m_aag->GetFace(tag);

        Handle(Geom_Plane) occPlane;
        if ( !asiAlgo_Utils::IsPlanar(face, occPlane, false) )
          continue;

        t_ptr<t_plane> pln = cascade::GetMobiusPlane(occPlane);
        m_planarDomains.Bind(tag, pln);
      }
    }

  public:

    //! Inverts the passed `xyz` point onto an analytical surface corresponding
    //! to the curved domain with the `tag` ID.
    //! \param[in]  tag the domain ID.
    //! \param[in]  xyz the point to invert.
    //! \param[out] uv  the UV coordinates of the projection point.
    //! \return false if inversion is not done or not successful.
    virtual bool
      InvertPoint(const int    tag,
                  const t_xyz& xyz,
                  t_uv&        uv)
    {
      if ( !m_planarDomains.IsBound(tag) )
        return false;

      t_ptr<t_plane> pln = m_planarDomains(tag);

      pln->InvertPoint(xyz, uv);
      return true;
    }

  protected:

    Handle(asiAlgo_AAG)     m_aag;    //!< AAG instance.
    std::unordered_set<int> m_domain; //!< Domain of interest.

    //! Planar domains.
    NCollection_DataMap< int, t_ptr<t_plane> > m_planarDomains;

  };

  //! Converts a TopoDS_Face to a nest_Part (outer loop + inner loops)
  //! by discarding the Z coordinate.
  t_ptr<nest_Part> ConvertFaceToNestPart(const TopoDS_Face& face)
  {
    // Outer wire.
    TopoDS_Wire outerWire = BRepTools::OuterWire(face);
    t_ptr<t_polygon> outer = cascade::GetMobiusPgonDiscardZ(outerWire);

    // Inner wires (holes).
    std::vector< t_ptr<t_polygon> > inner;
    //
    for ( TopExp_Explorer wExp(face, TopAbs_WIRE); wExp.More(); wExp.Next() )
    {
      const TopoDS_Wire& w = TopoDS::Wire( wExp.Current() );
      if ( w.IsSame(outerWire) )
        continue;

      inner.push_back( cascade::GetMobiusPgonDiscardZ(w) );
    }

    return new nest_Part(outer, inner);
  }
#endif
}

//-----------------------------------------------------------------------------

Handle(asiEngine_Model)        cmdMobius::model = nullptr;
Handle(asiUI_CommonFacilities) cmdMobius::cf    = nullptr;

//-----------------------------------------------------------------------------

void cmdMobius::ClearViewers(const bool repaint)
{
  if ( cf.IsNull() )
    return;

  // Get all presentation managers
  const vtkSmartPointer<asiVisu_PrsManager>& partPM   = cf->ViewerPart->PrsMgr();
  const vtkSmartPointer<asiVisu_PrsManager>& hostPM   = cf->ViewerHost->PrsMgr();
  const vtkSmartPointer<asiVisu_PrsManager>& domainPM = cf->ViewerDomain->PrsMgr();

  // Update viewers
  partPM  ->DeleteAllPresentations();
  hostPM  ->DeleteAllPresentations();
  domainPM->DeleteAllPresentations();

  if ( repaint )
  {
    cf->ViewerPart  ->Repaint();
    cf->ViewerHost  ->Repaint();
    cf->ViewerDomain->Repaint();
  }
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_Init(const Handle(asiTcl_Interp)& interp,
                     int                          argc,
                     const char**                 argv)
{
#if defined USE_MOBIUS
  (void) argc;
  (void) argv;

  // Get shape.
  Handle(asiData_PartNode) part_n = cmdMobius::model->GetPartNode();
  TopoDS_Shape             shape  = part_n->GetShape();
  //
  if ( shape.IsNull() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Part shape is null.");
    return TCL_ERROR;
  }

  asiAlgo_MeshMerge meshMerge(shape, asiAlgo_MeshMerge::Mode_MobiusMesh);
  const t_ptr<t_mesh>& mesh = meshMerge.GetMobiusMesh();

  // Compose the domain of interest.
  t_domain domain = ::ComposePlanarDomain();
  //
  t_ptr<SurfAdapter> surfAdt = new SurfAdapter(part_n->GetAAG(), domain);
  //
  mesh->SetSurfAdapter(surfAdt);

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Num. of triangles: %1."
                                                        << mesh->GetNumTriangles() );

  // Get triangulation node.
  Handle(asiData_TriangulationNode) tris_n = cmdMobius::model->GetTriangulationNode();

  // Update data model.
  cmdMobius::model->OpenCommand();
  {
    tris_n->SetTriangulation(mesh);
  }
  cmdMobius::model->CommitCommand();

  // Update UI.
  cmdMobius::cf->ViewerPart->PrsMgr()->Actualize(tris_n);
  cmdMobius::cf->ObjectBrowser->Populate();

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_ComputeNorms(const Handle(asiTcl_Interp)& interp,
                             int                          argc,
                             const char**                 argv)
{
#if defined USE_MOBIUS
  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  // Compute norm of each triangle.
  Handle(HIntArray)                elemIds;
  Handle(HRealArray)               elemNorms;
  NCollection_DataMap<int, gp_Vec> norms;
  int                              tidx = 0;
  //
  for ( t_mesh::TriangleIterator tit(mesh); tit.More(); tit.Next(), ++tidx )
  {
    poly_TriangleHandle ht = tit.Current();

    // Compute norm.
    t_xyz N;
    if ( !mesh->ComputeNormal(ht, N) )
      continue;

    norms.Bind( tidx, cascade::GetOpenCascadeVec(N) );
  }

  // Convert to plain arrays.
  asiAlgo_MeshComputeNorms::GetResultArrays(norms, elemIds, elemNorms);

  // Create Data Node for the norms.
  Handle(asiData_MeshNormsNode) norms_n;
  //
  cmdMobius::model->OpenCommand();
  {
    norms_n = asiEngine_Tessellation(cmdMobius::model).CreateNorms(cmdMobius::model->GetTriangulationNode(),
                                                                  "Normal field",
                                                                   true); // Elemental.
    //
    norms_n->SetIDs(elemIds);
    norms_n->SetVectors(elemNorms);
  }
  cmdMobius::model->CommitCommand();

  // Update UI.
  cmdMobius::cf->ViewerPart->PrsMgr()->Actualize(norms_n);
  cmdMobius::cf->ObjectBrowser->Populate();

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_FlipEdges(const Handle(asiTcl_Interp)& interp,
                          int                          argc,
                          const char**                 argv)
{
#if defined USE_MOBIUS
  // Get triangulation.
  Handle(asiData_TriangulationNode)
    tris_n = cmdMobius::model->GetTriangulationNode();

  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  // Get the desired number of flipping iterations.
  int iter = 1;
  interp->GetKeyValue(argc, argv, "iter", iter);

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Num. of triangles: %1. To flip edges in %2 iteration(s)."
                                                        << mesh->GetNumTriangles() << iter );

  // Check if there's any user selection to process.
  TColStd_PackedMapOfInteger facetIds;
  trisApi.GetHighlightedFacets(facetIds);
  //
  if ( !facetIds.Extent() ) // Entire mesh.
  {
    TIMER_NEW
    TIMER_GO

    // Flip edges.
    for ( int i = 0; i < iter; ++i )
    {
      mesh->ComputeEdges();
      mesh->FlipEdges(1./180.*M_PI, 5./180.*M_PI);
    }

    TIMER_FINISH
    TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Flip edges")
  }
  else if ( facetIds.Extent() == 2 )
  {
    poly_TriangleHandle th[2] = { poly_TriangleHandle( facetIds.GetMinimalMapped() ),
                                  poly_TriangleHandle( facetIds.GetMaximalMapped() ) };

    mesh->ComputeEdges();

    poly_EdgeHandle he = mesh->FindEdge(th[0], th[1]);
    //
    if ( !he.IsValid() )
    {
      interp->GetProgress().SendLogMessage(LogErr(Normal) << "The selected triangles have no common edge.");
      return TCL_ERROR;
    }

    const bool force = interp->HasKeyword(argc, argv, "force");
    bool       isOk  = false;

    TIMER_NEW
    TIMER_GO

    mesh->ComputeEdges();

    // Flip the common edge.
    if ( force )
      isOk = mesh->FlipEdge(he, 1./180.*M_PI, 15./180.*M_PI, false, false);
    else
      isOk = mesh->FlipEdge(he);

    if ( !isOk )
    {
      if ( !force )
        interp->GetProgress().SendLogMessage(LogErr(Normal) << "Cannot flip the edge (try '-force').");
      else
        interp->GetProgress().SendLogMessage(LogErr(Normal) << "Cannot forcibly flip the edge.");

      return TCL_ERROR;
    }

    TIMER_FINISH
    TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Flip edge")
  }
  else
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Please, select two adjacent triangles.");
    return TCL_ERROR;
  }

  // Update data model.
  cmdMobius::model->OpenCommand();
  {
    tris_n->SetTriangulation(mesh);
  }
  cmdMobius::model->CommitCommand();

  // Update UI.
  cmdMobius::cf->ViewerPart->PrsMgr()->Actualize(tris_n);
  cmdMobius::cf->ObjectBrowser->Populate();

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_FindAdjacent(const Handle(asiTcl_Interp)& interp,
                             int                          argc,
                             const char**                 argv)
{
#if defined USE_MOBIUS
  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Check if there's any user selection to process.
  TColStd_PackedMapOfInteger facetIds;
  trisApi.GetHighlightedFacets(facetIds);
  //
  if ( !facetIds.Extent() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "No facets are selected.");
    return TCL_ERROR;
  }

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  TIMER_NEW
  TIMER_GO

  // Whether to find adjacent elements by vertices.
  const bool byVertices = interp->HasKeyword(argc, argv, "v");
  //
  if ( !byVertices )
  {
    // Compute links.
    mesh->ComputeEdges();
  }

  // Find triangles.
  TColStd_PackedMapOfInteger foundIds;
  //
  for ( TColStd_PackedMapOfInteger::Iterator fit(facetIds); fit.More(); fit.Next() )
  {
    const int fid = fit.Key(); // Mobius indices are 0-based.
    const poly_TriangleHandle th(fid);

    std::vector<poly_TriangleHandle> ths;

    if ( interp->HasKeyword(argc, argv, "v") )
    {
      std::unordered_set<poly_TriangleHandle> thsSet;
      mesh->FindAdjacentByVertices(th, thsSet);
      //
      for ( const auto& ath : thsSet )
        ths.push_back(ath);
    }
    else
    {
      if ( !mesh->FindAdjacentByEdges(th, ths) )
      {
        interp->GetProgress().SendLogMessage(LogErr(Normal) << "Cannot find adjacent triangles.");
        return TCL_ERROR;
      }
    }

    for ( const auto& _th : ths )
      foundIds.Add(_th.iIdx); // OpenCascade triangles are 1-based.
  }
  //
  foundIds.Subtract(facetIds); // Do not pass the initially selected facets.

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Find adjacent triangles")

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Num. of triangles found: %1."
                                                        << foundIds.Extent() );

  trisApi.HighlightFacets(foundIds);

  *interp << foundIds;

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_GrowRegion(const Handle(asiTcl_Interp)& interp,
                           int                          argc,
                           const char**                 argv)
{
#if defined USE_MOBIUS
  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Check if there's any user selection to process.
  TColStd_PackedMapOfInteger facetIds;
  trisApi.GetHighlightedFacets(facetIds);
  //
  if ( !facetIds.Extent() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "No facets are selected.");
    return TCL_ERROR;
  }
  //
  if ( facetIds.Extent() != 1 )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Please, select one facet.");
    return TCL_ERROR;
  }

  poly_TriangleHandle hseed( facetIds.GetMinimalMapped() );

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  TIMER_NEW
  TIMER_GO

  std::unordered_set<poly_TriangleHandle> region;
  mesh->GrowRegion(hseed, region);

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Grow region")

  // Find triangles.
  TColStd_PackedMapOfInteger foundIds;
  //
  for ( const auto h : region )
  {
    foundIds.Add(h.iIdx);
  }

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Num. of triangles in the collected region: %1."
                                                        << foundIds.Extent() );

  trisApi.HighlightFacets(foundIds);

  *interp << foundIds;

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_CountCComps(const Handle(asiTcl_Interp)& interp,
                            int                          argc,
                            const char**                 argv)
{
#if defined USE_MOBIUS
  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  TIMER_NEW
  TIMER_GO

  std::vector< std::unordered_set<poly_TriangleHandle> > ccomps;
  mesh->ComputeCComponents(ccomps);

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Compute connected components")

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Num. of connected components: %1."
                                                        << (int) ( ccomps.size() ) );

  *interp << (int) ( ccomps.size() );

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_FindBoundary(const Handle(asiTcl_Interp)& interp,
                             int                          argc,
                             const char**                 argv)
{
#if defined USE_MOBIUS
  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  TIMER_NEW
  TIMER_GO

  // Compute links.
  mesh->ComputeEdges();

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Compute links")

  TIMER_RESET
  TIMER_GO

  // Find boundary.
  std::vector<poly_EdgeHandle>     bndEdges;
  std::vector<poly_TriangleHandle> bndTris;
  //
  mesh->FindBoundaryEdges(bndEdges, bndTris);

  if ( interp->HasKeyword(argc, argv, "draw") )
  {
    for ( const auto he : bndEdges )
    {
      poly_Edge e;
      mesh->GetEdge(he, e);

      t_xyz V[2];
      mesh->GetVertex(e.hVertices[0], V[0]);
      mesh->GetVertex(e.hVertices[1], V[1]);

      gp_XYZ P[2] = { gp_XYZ( V[0].X(), V[0].Y(), V[0].Z() ),
                      gp_XYZ( V[1].X(), V[1].Y(), V[1].Z() ) };

      interp->GetPlotter().DRAW_LINK(P[0], P[1], Color_Red, "bnd");
    }
  }

  TColStd_PackedMapOfInteger foundIds;
  for ( const auto ht : bndTris )
    foundIds.Add(ht.iIdx);

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Find boundary triangles")

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Num. of boundary triangles found: %1."
                                                        << foundIds.Extent() );

  trisApi.HighlightFacets(foundIds);

  *interp << foundIds;

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_RefineMidpoints(const Handle(asiTcl_Interp)& interp,
                                int                          argc,
                                const char**                 argv)
{
#if defined USE_MOBIUS
  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);
  //
  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "%1 triangles in the active mesh."
                                                        << mesh->GetNumTriangles() );

  // Compose the domain of interest.
  t_domain domain;
  if ( interp->HasKeyword(argc, argv, "planar") )
    domain = ::ComposePlanarDomain();

  // Check if there's any user selection to process.
  TColStd_PackedMapOfInteger facetIds;
  trisApi.GetHighlightedFacets(facetIds);
  //
  if ( !facetIds.Extent() )
  {
    TIMER_NEW
    TIMER_GO

    double areaThreshold = 0.01;
    double lenThreshold  = 0.01;
    //
    interp->GetKeyValue(argc, argv, "minarea", areaThreshold);

    // Compute areas.
    std::vector<poly_TriangleHandle> ths;
    std::vector<double>              tAreas;
    std::vector<int>                 tIds;
    std::vector<int>                 tNums;
    //
    for ( t_mesh::TriangleIterator tit(mesh); tit.More(); tit.Next() )
    {
      poly_TriangleHandle th( tit.Current() );
      poly_Triangle<>     t;
      //
      if ( !mesh->GetTriangle(th, t) || t.IsDeleted() )
        continue;

      tAreas .push_back( mesh->ComputeArea(th) );
      tIds   .push_back( tit.Current().GetIdx() );
      tNums  .push_back( int( tNums.size() ) );
    }

    // Sort facets by descending areas.
    std::sort( tNums.begin(), tNums.end(),
               [&](const int a, const int b)
               {
                 return tAreas[a] > tAreas[b];
               } );

    // Refine. Notice that we do not use triangle iterator here as more triangles
    // are added as long as we refine.
    for ( int idx : tNums )
    {
      poly_TriangleHandle th(tIds[idx]);
      poly_Triangle<>     t;

      // Get the next triangle to process.
      mesh->GetTriangle(th, t);
      //
      if ( t.IsDeleted() )
        continue;

      // Check that this triangle is in the domain.
      if ( !domain.empty() && !domain.count( t.GetFaceRef() ) )
        continue;

      // Refine triangle based on its size.
      const double area = mesh->ComputeArea(th);
      const double len  = mesh->ComputeMaxLen(th);

      /*std::cout << "triangle " << idx << ": (area, len) = ("
                << area << ", " << len << ")" << std::endl;*/

      if ( (area > areaThreshold) || (len > lenThreshold) )
      {
        mesh->RefineByMidpoint(th);
      }
    }

    TIMER_FINISH
    TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Midpoint refine")
  }
  else
  {
    // Refine triangles.
    for ( TColStd_PackedMapOfInteger::Iterator fit(facetIds); fit.More(); fit.Next() )
    {
      const int fid = fit.Key();

      interp->GetProgress().SendLogMessage(LogInfo(Normal) << "Refining facet #%1." << fid);

      if ( !mesh->RefineByMidpoint( poly_TriangleHandle(fid) ) )
      {
        interp->GetProgress().SendLogMessage(LogErr(Normal) << "Cannot refine by midpoint.");
        return TCL_ERROR;
      }
    }
  }

  // Update Data Model.
  cmdMobius::model->OpenCommand();
  {
    cmdMobius::model->GetTriangulationNode()->SetTriangulation(mesh);
  }
  cmdMobius::model->CommitCommand();

  // Actualize.
  if ( cmdMobius::cf->ViewerPart )
    cmdMobius::cf->ViewerPart->PrsMgr()->Actualize( cmdMobius::model->GetTriangulationNode() );

  return TCL_OK;
#else
  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");
  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_RefineByMidedges(const Handle(asiTcl_Interp)& interp,
                                 int                          argc,
                                 const char**                 argv)
{
#if defined USE_MOBIUS
  // Get triangulation.
  Handle(asiData_TriangulationNode)
    tris_n = cmdMobius::model->GetTriangulationNode();

  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  // Compose the domain of interest.
  t_domain domain;
  if ( interp->HasKeyword(argc, argv, "planar") )
    domain = ::ComposePlanarDomain();

  // Check if there's any user selection to process.
  TColStd_PackedMapOfInteger facetIds;
  trisApi.GetHighlightedFacets(facetIds);
  //
  if ( !facetIds.Extent() )
  {
    TIMER_NEW
    TIMER_GO

    // Compute links.
    mesh->ComputeEdges();

    double areaThreshold = 0.01;
    double lenThreshold  = 0.01;
    //
    interp->GetKeyValue(argc, argv, "minarea", areaThreshold);
    interp->GetKeyValue(argc, argv, "minlen",  lenThreshold);

    const int maxIter = 1;
    bool      stop    = false;
    int       iter    = 0;

    // Refine. Notice that we do not use triangle iterator here as more triangles
    // are added as long as we refine.
    do
    {
      // Compute areas.
      std::vector<poly_TriangleHandle> ths;
      std::vector<double>              tAreas;
      std::vector<int>                 tIds;
      std::vector<int>                 tNums;
      //
      for ( t_mesh::TriangleIterator tit(mesh); tit.More(); tit.Next() )
      {
        poly_TriangleHandle th( tit.Current() );
        poly_Triangle<>     t;
        //
        if ( !mesh->GetTriangle(th, t) || t.IsDeleted() )
          continue;

        tAreas .push_back( mesh->ComputeArea(th) );
        tIds   .push_back( tit.Current().GetIdx() );
        tNums  .push_back( int( tNums.size() ) );
      }

      // Sort facets by descending areas.
      std::sort( tNums.begin(), tNums.end(),
                 [&](const int a, const int b)
                 {
                   return tAreas[a] > tAreas[b];
                 } );

      bool anyRefined = false;
      //
      for ( int idx : tNums )
      {
        poly_TriangleHandle th(tIds[idx]);
        poly_Triangle<>     t;

        // Get the next triangle to process.
        mesh->GetTriangle(th, t);
        //
        if ( t.IsDeleted() )
          continue;

        // Check that this triangle is in the domain.
        if ( !domain.empty() && !domain.count( t.GetFaceRef() ) )
          continue;

        // Refine triangle based on its size.
        const double area = mesh->ComputeArea(th);
        const double len  = mesh->ComputeMaxLen(th);

        /*std::cout << "triangle " << idx << ": (area, len) = ("
                  << area << ", " << len << ")" << std::endl;*/

        if ( (area > areaThreshold) && (len > lenThreshold) )
        {
          mesh->RefineByMidedges(th);

          if ( !anyRefined ) anyRefined = true;
        }
      }

      if ( !anyRefined || (++iter >= maxIter) )
        stop = true;
    }
    while ( !stop );

    TIMER_FINISH
    TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Refine entire mesh by midedges")
  }
  else
  {
    TIMER_NEW
    TIMER_GO

    // Compute links.
    mesh->ComputeEdges();

    // Refine triangles.
    for ( TColStd_PackedMapOfInteger::Iterator fit(facetIds); fit.More(); fit.Next() )
    {
      const int fid = fit.Key(); // Mobius indices are 0-based.

      interp->GetProgress().SendLogMessage(LogInfo(Normal) << "Refining facet #%1." << fid);

      std::vector<poly_TriangleHandle> ths;
      if ( !mesh->RefineByMidedges(poly_TriangleHandle(fid), ths) )
      {
        interp->GetProgress().SendLogMessage(LogWarn(Normal) << "Cannot refine facet #%1 by midedges."
                                                             << fid);
        continue;
      }
    }

    TIMER_FINISH
    TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Refine selected facets by midedges")
  }

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Num. of triangles after refine: %1."
                                                        << mesh->GetNumTriangles() );

  // Update data model.
  cmdMobius::model->OpenCommand();
  {
    tris_n->SetTriangulation(mesh);
  }
  cmdMobius::model->CommitCommand();

  // Update UI.
  cmdMobius::cf->ViewerPart->PrsMgr()->Actualize(tris_n);
  cmdMobius::cf->ObjectBrowser->Populate();

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_CollapseEdge(const Handle(asiTcl_Interp)& interp,
                             int                          argc,
                             const char**                 argv)
{
#if defined USE_MOBIUS
  // Get triangulation.
  Handle(asiData_TriangulationNode)
    tris_n = cmdMobius::model->GetTriangulationNode();

  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  // Check if there's any user selection to process.
  TColStd_PackedMapOfInteger facetIds;
  trisApi.GetHighlightedFacets(facetIds);
  //
  if ( facetIds.Extent() != 2 )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Please, select two adjacent triangles.");
    return TCL_ERROR;
  }

  TIMER_NEW
  TIMER_GO

  // Compute links.
  mesh->ComputeEdges();

  poly_TriangleHandle th[2] = { poly_TriangleHandle( facetIds.GetMinimalMapped() ),
                                poly_TriangleHandle( facetIds.GetMaximalMapped() ) };

  poly_EdgeHandle he = mesh->FindEdge(th[0], th[1]);
  //
  if ( !he.IsValid() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "The selected triangles have no common edge.");
    return TCL_ERROR;
  }

  const bool force = interp->HasKeyword(argc, argv, "force");
  bool       isOk  = false;

  // Collapse the common edge.
  if ( force )
    isOk = mesh->CollapseEdge(he, false, false);
  else
    isOk = mesh->CollapseEdge(he, true, true, 0.01);

  if ( !isOk )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Cannot collapse the edge (try '-force').");
    return TCL_ERROR;
  }

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Collapse edge")

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Num. of triangles after edge collapse: %1."
                                                        << mesh->GetNumTriangles() );

  // Update data model.
  cmdMobius::model->OpenCommand();
  {
    tris_n->SetTriangulation(mesh);
  }
  cmdMobius::model->CommitCommand();

  // Update UI.
  cmdMobius::cf->ViewerPart->PrsMgr()->Actualize(tris_n);
  cmdMobius::cf->ObjectBrowser->Populate();

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_CollapseEdges(const Handle(asiTcl_Interp)& interp,
                              int                          argc,
                              const char**                 argv)
{
#if defined USE_MOBIUS
  // Get triangulation.
  Handle(asiData_TriangulationNode)
    tris_n = cmdMobius::model->GetTriangulationNode();

  // Read max edge length.
  double maxLen = 1.;
  interp->GetKeyValue(argc, argv, "maxlen", maxLen);

  // Compose the domain of interest.
  t_domain domain;
  if ( interp->HasKeyword(argc, argv, "planar") )
    domain = ::ComposePlanarDomain();

  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  TIMER_NEW
  TIMER_GO

  const int maxIter = 1;//10;
  bool      stop    = false;
  int       iter    = 0;
  int       nbDone  = 0;

  mesh->ComputeEdges();

  // Refine.
  do
  {
    bool anyRefined = false;
    //
    for ( t_mesh::EdgeIterator eit(mesh); eit.More(); eit.Next() )
    {
      const poly_EdgeHandle eh = eit.Current();
      poly_Edge             e;

      // Get the next edge.
      mesh->GetEdge(eh, e);
      //
      if ( e.IsDeleted() )
        continue;

      t_xyz V[2];
      mesh->GetVertex(e.hVertices[0], V[0]);
      mesh->GetVertex(e.hVertices[1], V[1]);

      // Refine triangle based on its size.
      const double len = (V[1] - V[0]).Modulus();
      //
      if ( len < maxLen )
      {
        if ( mesh->CollapseEdge(eh, true, true, 0.01, domain) )
        {
          nbDone++;

          //mesh->ComputeEdges();
        }

        if ( !anyRefined ) anyRefined = true;
      }
    }

    if ( !anyRefined || (++iter >= maxIter) )
      stop = true;
  }
  while ( !stop );

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Collapse edges")

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Num. of edges collapsed: %1."
                                                        << nbDone );

  // Update data model.
  cmdMobius::model->OpenCommand();
  {
    tris_n->SetTriangulation(mesh);
  }
  cmdMobius::model->CommitCommand();

  // Update UI.
  cmdMobius::cf->ViewerPart->PrsMgr()->Actualize(tris_n);
  cmdMobius::cf->ObjectBrowser->Populate();

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_Smooth(const Handle(asiTcl_Interp)& interp,
                       int                          argc,
                       const char**                 argv)
{
#if defined USE_MOBIUS
  Handle(asiData_TriangulationNode)
    tris_n = cmdMobius::model->GetTriangulationNode();

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  TIMER_NEW
  TIMER_GO

  int iter = 1;
  interp->GetKeyValue(argc, argv, "iter", iter);

  // Compose the domain of interest.
  t_domain domain;
  if ( interp->HasKeyword(argc, argv, "planar") )
    domain = ::ComposePlanarDomain();

  const int numTris = mesh->GetNumTriangles();

  interp->GetProgress().SendLogMessage(LogInfo(Normal) << "%1 triangles to smooth in %2 iteration(s)."
                                                       << numTris << iter);

  mesh->ComputeEdges();
  mesh->Smooth(iter, domain);

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Smooth")

  // Update Data Model.
  cmdMobius::model->OpenCommand();
  {
    tris_n->SetTriangulation(mesh);
  }
  cmdMobius::model->CommitCommand();

  // Actualize.
  if ( cmdMobius::cf->ViewerPart )
    cmdMobius::cf->ViewerPart->PrsMgr()->Actualize(tris_n);

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_RefineInc(const Handle(asiTcl_Interp)& interp,
                          int                          argc,
                          const char**                 argv)
{
#if defined USE_MOBIUS
  /* =============
   *  Preparation.
   * ============= */

  Handle(asiData_TriangulationNode)
    tris_n = cmdMobius::model->GetTriangulationNode();

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  // Compose the domain of interest.
  t_domain domain = ::ComposePlanarDomain();

  double coeff = 0.33;
  //
  if ( interp->HasKeyword(argc, argv, "fine") )
    coeff = 0.05;

  /* ============
   *  Refinement.
   * ============ */

  TIMER_NEW
  TIMER_GO

  // Get bounds to use for the fineness control.
  double xMin, xMax, yMin, yMax, zMin, zMax;
  mesh->GetBounds(xMin, xMax, yMin, yMax, zMin, zMax);

  // Derive the min element size.
  const double minDim  = Min(Abs(xMax - xMin), Min(Abs(yMax - yMin), Abs(zMax - zMin)));
  const double minLen  = minDim*coeff;
  const double minArea = minLen*minLen;

  interp->GetProgress().SendLogMessage(LogNotice(Normal) << "Min edge length: %1." << minLen);
  interp->GetProgress().SendLogMessage(LogNotice(Normal) << "Min triangle area: %1." << minArea);

  /* Next stage: refine midedges */

  const int maxIter = 4;
  bool      stop    = false;
  int       iter    = 0;

  mesh->ComputeEdges();

  // Refine. Notice that we do not use triangle iterator here as more triangles
  // are added as long as we refine.
  do
  {
    // Compute areas.
    std::vector<poly_TriangleHandle> ths;
    std::vector<double>              tAreas;
    std::vector<int>                 tIds;
    std::vector<int>                 tNums;
    //
    for ( t_mesh::TriangleIterator tit(mesh); tit.More(); tit.Next() )
    {
      poly_TriangleHandle th( tit.Current() );
      poly_Triangle<>     t;
      //
      if ( !mesh->GetTriangle(th, t) || t.IsDeleted() )
        continue;

      tAreas .push_back( mesh->ComputeArea(th) );
      tIds   .push_back( tit.Current().GetIdx() );
      tNums  .push_back( int( tNums.size() ) );
    }

    // Sort facets by descending areas.
    std::sort( tNums.begin(), tNums.end(),
                [&](const int a, const int b)
                {
                  return tAreas[a] > tAreas[b];
                } );

    bool anyRefined = false;
    //
    for ( int idx : tNums )
    {
      poly_TriangleHandle th(tIds[idx]);
      poly_Triangle<>     t;

      // Get the next triangle to process.
      mesh->GetTriangle(th, t);
      //
      if ( t.IsDeleted() )
        continue;

      // Check that this triangle is in the domain.
      if ( !domain.empty() && !domain.count( t.GetFaceRef() ) )
        continue;

      // Refine triangle based on its size.
      const double area = mesh->ComputeArea(th);
      const double len  = mesh->ComputeMaxLen(th);

      /*std::cout << "triangle " << idx << ": (area, len) = ("
                << area << ", " << len << ")" << std::endl;*/

      if ( (area > minArea) || (len > minLen) )
      {
        mesh->RefineByMidedges(th);

        if ( !anyRefined ) anyRefined = true;
      }
    }

    if ( !anyRefined || (++iter >= maxIter) )
      stop = true;

    if ( !stop )
    {
      mesh->FlipEdges(1./180.*M_PI, 5./180.*M_PI);
      mesh->ComputeEdges();
    }
  }
  while ( !stop );

  /* Next stage: refine my midpoints */

  {
    // Compute areas.
    std::vector<poly_TriangleHandle> ths;
    std::vector<double>              tAreas;
    std::vector<int>                 tIds;
    std::vector<int>                 tNums;
    //
    for ( t_mesh::TriangleIterator tit(mesh); tit.More(); tit.Next() )
    {
      poly_TriangleHandle th( tit.Current() );
      poly_Triangle<>     t;
      //
      if ( !mesh->GetTriangle(th, t) || t.IsDeleted() )
        continue;

      tAreas .push_back( mesh->ComputeArea(th) );
      tIds   .push_back( tit.Current().GetIdx() );
      tNums  .push_back( int( tNums.size() ) );
    }

    // Sort facets by descending areas.
    std::sort( tNums.begin(), tNums.end(),
               [&](const int a, const int b)
               {
                 return tAreas[a] > tAreas[b];
               } );

    // Refine. Notice that we do not use triangle iterator here as more triangles
    // are added as long as we refine.
    for ( int idx : tNums )
    {
      poly_TriangleHandle th(tIds[idx]);
      poly_Triangle<>     t;

      // Get the next triangle to process.
      mesh->GetTriangle(th, t);
      //
      if ( t.IsDeleted() )
        continue;

      // Check that this triangle is in the domain.
      if ( !domain.empty() && !domain.count( t.GetFaceRef() ) )
        continue;

      // Refine triangle based on its size.
      const double area = mesh->ComputeArea(th);
      const double len  = mesh->ComputeMaxLen(th);

      /*std::cout << "triangle " << idx << ": (area, len) = ("
                << area << ", " << len << ")" << std::endl;*/

      if ( (area > minArea) && (len > minLen) )
      {
        mesh->RefineByMidpoint(th);
      }
    }
  }

  /* Next stage: split boundary edges */

  // Find boundary.
  //std::vector<poly_EdgeHandle>     bndEdges;
  //std::vector<poly_TriangleHandle> bndTris;
  ////
  //mesh->FindBoundaryEdges(bndEdges, bndTris);

  //for ( const auto he : bndEdges )
  //{
  //  mesh->SplitEdge(he);
  //}

  /* Stage 03: flip edges */

  // Flip edges.
  for ( int i = 0; i < maxIter; ++i )
  {
    mesh->ComputeEdges();
    mesh->FlipEdges(1./180.*M_PI, 5./180.*M_PI);
  }

  /* Next stage: smooth mesh */

  mesh->ComputeEdges();

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Are intersecting: %1."
                                                        << mesh->AreSelfIntersecting(domain) );

  mesh->Smooth(1, domain, true);

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Are intersecting: %1."
                                                        << mesh->AreSelfIntersecting(domain) );

  /* Next stage: flip edges */

  // Flip edges.
  for ( int i = 0; i < maxIter; ++i )
  {
    mesh->ComputeEdges();
    mesh->FlipEdges(1./180.*M_PI, 5./180.*M_PI);
  }

  /* Next stage: smooth mesh */

  mesh->ComputeEdges();
  mesh->Smooth(10, domain, true);

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Are intersecting: %1."
                                                        << mesh->AreSelfIntersecting(domain) );

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Incremental refine")

  /* ==============
   *  Finalization.
   * ============== */

  // Update Data Model.
  cmdMobius::model->OpenCommand();
  {
    tris_n->SetTriangulation(mesh);
  }
  cmdMobius::model->CommitCommand();

  // Actualize.
  cmdMobius::cf->ViewerPart->PrsMgr()->Actualize(tris_n);

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_Check(const Handle(asiTcl_Interp)& interp,
                      int                          argc,
                      const char**                 argv)
{
#if defined USE_MOBIUS
  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  // Check if there's any user selection to process.
  TColStd_PackedMapOfInteger facetIds;
  trisApi.GetHighlightedFacets(facetIds);
  //
  if ( facetIds.IsEmpty() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Please, select facet(s).");
    return TCL_ERROR;
  }

  for ( TColStd_PackedMapOfInteger::Iterator fit(facetIds); fit.More(); fit.Next() )
  {
    const poly_TriangleHandle ht( fit.Key() );

    const double L = mesh->ComputeMaxLen(ht);
    const double A = mesh->ComputeArea(ht);
    const double J = mesh->ComputeScaledJacobian(ht);

    interp->GetProgress().SendLogMessage(LogInfo(Normal) << "Max length of the facet %1 is %2."
                                                         << ht.GetIdx() << L);

    interp->GetProgress().SendLogMessage(LogInfo(Normal) << "Area of the facet %1 is %2."
                                                         << ht.GetIdx() << A);

    interp->GetProgress().SendLogMessage(LogInfo(Normal) << "Scaled Jacobian of the facet %1 is %2."
                                                         << ht.GetIdx() << J);
  }

  return TCL_OK;
#else
  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");
  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_SplitEdge(const Handle(asiTcl_Interp)& interp,
                          int                          argc,
                          const char**                 argv)
{
#if defined USE_MOBIUS
  // Get triangulation.
  Handle(asiData_TriangulationNode)
    tris_n = cmdMobius::model->GetTriangulationNode();

  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  // Check if there's any user selection to process.
  TColStd_PackedMapOfInteger facetIds;
  trisApi.GetHighlightedFacets(facetIds);
  //
  if ( facetIds.Extent() != 2 )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Please, select two adjacent triangles.");
    return TCL_ERROR;
  }

  TIMER_NEW
  TIMER_GO

  // Compute links.
  mesh->ComputeEdges();

  poly_TriangleHandle th[2] = { poly_TriangleHandle( facetIds.GetMinimalMapped() ),
                                poly_TriangleHandle( facetIds.GetMaximalMapped() ) };

  poly_EdgeHandle he = mesh->FindEdge(th[0], th[1]);
  //
  if ( !he.IsValid() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "The selected triangles have no common edge.");
    return TCL_ERROR;
  }

  // Split the common edge.
  if ( !mesh->SplitEdge(he) )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Cannot split the edge.");
    return TCL_ERROR;
  }

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Split edge")

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Num. of triangles after edge split: %1."
                                                        << mesh->GetNumTriangles() );

  // Update data model.
  cmdMobius::model->OpenCommand();
  {
    tris_n->SetTriangulation(mesh);
  }
  cmdMobius::model->CommitCommand();

  // Update UI.
  cmdMobius::cf->ViewerPart->PrsMgr()->Actualize(tris_n);
  cmdMobius::cf->ObjectBrowser->Populate();

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_SplitBoundary(const Handle(asiTcl_Interp)& interp,
                              int                          argc,
                              const char**                 argv)
{
#if defined USE_MOBIUS
  // Get triangulation.
  Handle(asiData_TriangulationNode)
    tris_n = cmdMobius::model->GetTriangulationNode();

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  TIMER_NEW
  TIMER_GO

  // Compute links.
  mesh->ComputeEdges();

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Compute links")

  TIMER_RESET
  TIMER_GO

  // Find boundary.
  std::vector<poly_EdgeHandle>     bndEdges;
  std::vector<poly_TriangleHandle> bndTris;
  //
  mesh->FindBoundaryEdges(bndEdges, bndTris);

  if ( interp->HasKeyword(argc, argv, "draw") )
  {
    for ( const auto he : bndEdges )
    {
      poly_Edge e;
      mesh->GetEdge(he, e);

      t_xyz V[2];
      mesh->GetVertex(e.hVertices[0], V[0]);
      mesh->GetVertex(e.hVertices[1], V[1]);

      gp_XYZ P[2] = { gp_XYZ( V[0].X(), V[0].Y(), V[0].Z() ),
                      gp_XYZ( V[1].X(), V[1].Y(), V[1].Z() ) };

      interp->GetPlotter().DRAW_LINK(P[0], P[1], Color_Red, "bnd");
    }
  }

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Find boundary edges")

  TIMER_RESET
  TIMER_GO

  for ( const auto he : bndEdges )
  {
    mesh->SplitEdge(he);
  }

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Split boundary edges")

  // Update data model.
  cmdMobius::model->OpenCommand();
  {
    tris_n->SetTriangulation(mesh);
  }
  cmdMobius::model->CommitCommand();

  // Update UI.
  cmdMobius::cf->ViewerPart->PrsMgr()->Actualize(tris_n);
  cmdMobius::cf->ObjectBrowser->Populate();

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_FindDomainEdges(const Handle(asiTcl_Interp)& interp,
                                int                          argc,
                                const char**                 argv)
{
#if defined USE_MOBIUS
  int domainId = -1;
  if ( !interp->GetKeyValue(argc, argv, "domain", domainId) )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "The domain ID is not specified.");
    return TCL_ERROR;
  }

  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  TIMER_NEW
  TIMER_GO

  // Compute links.
  mesh->ComputeEdges();

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Compute links")

  TIMER_RESET
  TIMER_GO

  // Find boundary.
  std::vector<poly_EdgeHandle> innerEdges, bndEdges;
  //
  mesh->FindDomainEdges(domainId, innerEdges, bndEdges);

  if ( interp->HasKeyword(argc, argv, "draw") )
  {
    for ( const auto he : innerEdges )
    {
      poly_Edge e;
      mesh->GetEdge(he, e);

      t_xyz V[2];
      mesh->GetVertex(e.hVertices[0], V[0]);
      mesh->GetVertex(e.hVertices[1], V[1]);

      gp_XYZ P[2] = { gp_XYZ( V[0].X(), V[0].Y(), V[0].Z() ),
                      gp_XYZ( V[1].X(), V[1].Y(), V[1].Z() ) };

      interp->GetPlotter().DRAW_LINK(P[0], P[1], Color_Blue, "innerEdge");
    }

    for ( const auto he : bndEdges )
    {
      poly_Edge e;
      mesh->GetEdge(he, e);

      t_xyz V[2];
      mesh->GetVertex(e.hVertices[0], V[0]);
      mesh->GetVertex(e.hVertices[1], V[1]);

      gp_XYZ P[2] = { gp_XYZ( V[0].X(), V[0].Y(), V[0].Z() ),
                      gp_XYZ( V[1].X(), V[1].Y(), V[1].Z() ) };

      interp->GetPlotter().DRAW_LINK(P[0], P[1], Color_Magenta, "bndEdge");
    }
  }

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Find domain edges")

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Num. of inner edges found: %1."
                                                        << int( innerEdges.size() ) );
  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Num. of boundary edges found: %1."
                                                        << int( bndEdges.size() ) );

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_CheckDomainInter(const Handle(asiTcl_Interp)& interp,
                                 int                          argc,
                                 const char**                 argv)
{
#if defined USE_MOBIUS
  int domainId = -1;
  if ( !interp->GetKeyValue(argc, argv, "domain", domainId) )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "The domain ID is not specified.");
    return TCL_ERROR;
  }

  Handle(asiAlgo_AAG) aag = cmdMobius::model->GetPartNode()->GetAAG();
  //
  if ( aag.IsNull() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "AAG is null, so we cannot access the host surface for a domain.");
    return TCL_ERROR;
  }
  //
  if ( !aag->HasFace(domainId) )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Cannot find a face with the ID %1." << domainId);
    return TCL_ERROR;
  }

  Handle(Geom_Plane) occPlane;
  t_ptr<t_plane>     pln;
  //
  if ( asiAlgo_Utils::IsPlanar(aag->GetFace(domainId), occPlane, false) )
  {
    pln = cascade::GetMobiusPlane(occPlane);
  }
  else
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "The face with the ID %1 is not planar." << domainId);
    return TCL_ERROR;
  }

  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  TIMER_NEW
  TIMER_GO

  // Compute links.
  mesh->ComputeEdges();

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Compute links")

  // Find edges.
  std::vector<poly_EdgeHandle> innerEdges, bndEdges;
  //
  mesh->FindDomainEdges(domainId, innerEdges, bndEdges);

  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Num. of inner edges found: %1."
                                                        << int( innerEdges.size() ) );
  interp->GetProgress().SendLogMessage( LogInfo(Normal) << "Num. of boundary edges found: %1."
                                                        << int( bndEdges.size() ) );

  if ( interp->HasKeyword(argc, argv, "draw") )
    ::DrawLinks( innerEdges, bndEdges, mesh, pln, interp->GetPlotter() );

  TIMER_RESET
  TIMER_GO

  bool hasInters = false;
  for ( const auto he_inner : innerEdges )
  {
    for ( const auto he_bnd : bndEdges )
    {
      if ( ::HasIntersections( he_inner, he_bnd, mesh, pln, interp->GetProgress(), interp->GetPlotter() ) )
      {
        hasInters = true;
        break;
      }
    }

    if ( hasInters )
      break;
  }

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Find domain intersections")

  if ( hasInters )
    interp->GetProgress().SendLogMessage(LogWarn(Normal) << "Intersections detected.");
  else
    interp->GetProgress().SendLogMessage(LogInfo(Normal) << "No intersections detected.");

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_CheckInter(const Handle(asiTcl_Interp)& interp,
                           int                          argc,
                           const char**                 argv)
{
#if defined USE_MOBIUS
  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  TIMER_NEW
  TIMER_GO

  // Compute links.
  mesh->ComputeEdges();

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Compute links")

  std::unordered_set<int> domain = ::ComposePlanarDomain();

  TIMER_RESET
  TIMER_GO

  const bool areIntersecting = mesh->AreSelfIntersecting(domain);

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Find domain intersections")

  if ( areIntersecting )
    interp->GetProgress().SendLogMessage(LogWarn(Normal) << "Intersections detected.");
  else
    interp->GetProgress().SendLogMessage(LogInfo(Normal) << "No intersections detected.");

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_MakePlane(const Handle(asiTcl_Interp)& interp,
                          int                          argc,
                          const char**                 argv)
{
#if defined USE_MOBIUS
  // Get triangulation.
  Handle(asiData_TriangulationNode)
    tris_n = cmdMobius::model->GetTriangulationNode();

  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Get the active mesh.
  t_ptr<t_mesh> mesh = ::GetActiveMesh(interp, argc, argv);

  // Check if there's any user selection to process.
  TColStd_PackedMapOfInteger facetIds;
  trisApi.GetHighlightedFacets(facetIds);
  //
  if ( facetIds.Extent() != 1 )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Please, select one triangle.");
    return TCL_ERROR;
  }

  TIMER_NEW
  TIMER_GO

  poly_TriangleHandle th( facetIds.GetMinimalMapped() );

  poly_Triangle<> t;
  mesh->GetTriangle(th, t);

  t_xyz P[3];
  mesh->GetVertex( t.hVertices[0], P[0] );
  mesh->GetVertex( t.hVertices[1], P[1] );
  mesh->GetVertex( t.hVertices[2], P[2] );

  RTCD::Point a( P[0].X(), P[0].Y(), P[0].Z() );
  RTCD::Point b( P[1].X(), P[1].Y(), P[1].Z() );
  RTCD::Point c( P[2].X(), P[2].Y(), P[2].Z() );

  interp->GetPlotter().REDRAW_POINT( "a", gp_Pnt(a.x, a.y, a.z), Color_Red );
  interp->GetPlotter().REDRAW_POINT( "b", gp_Pnt(b.x, b.y, b.z), Color_Green );
  interp->GetPlotter().REDRAW_POINT( "c", gp_Pnt(c.x, c.y, c.z), Color_Blue );

  RTCD::Plane        plane    = RTCD::ComputePlane(a, b, c);
  Handle(Geom_Plane) occPlane = plane.ConvertToOpenCascade();

  // Move origin to the midpoint just for better visualization.
  t_xyz Pm = (P[0] + P[1] + P[2])/3.;
  //
  gp_Trsf T;
  T.SetTranslation( occPlane->Location(), cascade::GetOpenCascadePnt(Pm) );
  //
  occPlane->Transform(T);

  interp->GetPlotter().REDRAW_SURFACE( "halfspace", occPlane, Color_White );

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Make plane")

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_Orient(const Handle(asiTcl_Interp)& interp,
                       int                          argc,
                       const char**                 argv)
{
#if defined USE_MOBIUS
  (void) argc;
  (void) argv;

  // Get triangulation.
  Handle(asiData_TriangulationNode)
    tris_n = cmdMobius::model->GetTriangulationNode();

  asiEngine_Triangulation trisApi( cmdMobius::model,
                                   cmdMobius::cf->ViewerPart->PrsMgr(),
                                   interp->GetProgress(),
                                   interp->GetPlotter() );

  // Get the active mesh.
  t_ptr<t_mesh>
    mesh = cmdMobius::model->GetTriangulationNode()->GetTriangulation();
  //
  Handle(Poly_Triangulation)
    tris = cascade::GetOpenCascadeMesh(mesh);

  TIMER_NEW
  TIMER_GO

  asiAlgo_MeshOrient orient( tris, interp->GetProgress(), interp->GetPlotter() );
  //
  if ( !orient.Perform() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mesh orientation failed.");
    return TCL_ERROR;
  }

  gp_Trsf T = orient.GetTrsf();

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Orient mesh")

  // Transform the mesh.
  asiAlgo_Utils::ApplyTransformation(tris, T);

  // Update data model.
  cmdMobius::model->OpenCommand();
  {
    tris_n->SetTriangulation( cascade::GetMobiusMesh(tris) );
  }
  cmdMobius::model->CommitCommand();

  if ( !cmdMobius::cf.IsNull() )
  {
    // Update UI.
    cmdMobius::cf->ViewerPart->PrsMgr()->Actualize(tris_n);
    cmdMobius::cf->ObjectBrowser->Populate();
  }

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_IntersectMeshes(const Handle(asiTcl_Interp)& interp,
                                int                          argc,
                                const char**                 argv)
{
  (void) argc;
  (void) argv;

  Handle(asiEngine_Model)
    M = Handle(asiEngine_Model)::DownCast( interp->GetModel() );

  // 1-st argument.
  Handle(asiData_IVTessItemNode)
    tessNode1 = Handle(asiData_IVTessItemNode)::DownCast( M->FindNodeByName(argv[1]) );
  //
  if ( tessNode1.IsNull() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "There is no tessellation named '%1'."
                                                        << argv[1]);
    return TCL_ERROR;
  }

  // 2-nd argument.
  Handle(asiData_IVTessItemNode)
    tessNode2 = Handle(asiData_IVTessItemNode)::DownCast( M->FindNodeByName(argv[2]) );
  //
  if ( tessNode2.IsNull() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "There is no tessellation named '%1'."
                                                        << argv[2]);
    return TCL_ERROR;
  }

  Handle(ActData_Mesh) M1 = tessNode1->GetMesh();
  Handle(ActData_Mesh) M2 = tessNode2->GetMesh();

  TIMER_NEW
  TIMER_GO

  // Prepare BVH structures for both operand meshes.
  Handle(asiAlgo_BVHFacets) bvh1 = new asiAlgo_BVHFacets(M1);
  Handle(asiAlgo_BVHFacets) bvh2 = new asiAlgo_BVHFacets(M2);

  // Intersect meshes.
  collide::IntersectMeshMesh collider(bvh1, bvh2);
  //
  // Compute collisions.
  if ( !collider.Perform() )
  {
    interp->GetProgress().SendLogMessage(LogInfo(Normal) << "No collisions detected.");
    return TCL_OK; // No collisions.
  }

  const std::vector<int>& ints = collider.GetIntersectionIndexes();
  //
  if ( ints.empty() )
  {
    interp->GetProgress().SendLogMessage(LogInfo(Normal) << "No collisions detected.");
    return TCL_OK; // No collisions.
  }

  std::vector<int> m_idx1, m_idx2;
  const size_t size = ints.size();

  m_idx1.resize(size/ 2);
  m_idx2.resize(size/ 2);
  TColStd_PackedMapOfInteger idx1, idx2;
  for ( size_t ii = 0; ii < size; ii += 2 )
  {
    const int lidx1 = ints[ii];
    const int lidx2 = ints[ii + 1];
    idx1.Add(lidx1);
    idx2.Add(lidx2);

    m_idx1[ii / 2] = lidx1;
    m_idx2[ii / 2] = lidx2;
  }

  Handle(Poly_Triangulation) collision1, collision2;

  asiAlgo_MeshExtractPortion extractor1(M1);
  //
  if ( !extractor1.Perform(idx1, collision1) )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Cannot extract the collision zone for M1.");
    return TCL_ERROR;
  }

  asiAlgo_MeshExtractPortion extractor2(M2);
  //
  if ( !extractor2.Perform(idx2, collision2) )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Cannot extract the collision zone for M2.");
    return TCL_ERROR;
  }

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Collide meshes")

  interp->GetPlotter().REDRAW_TRIANGULATION("collision1", collision1, Color_Red, 1.);
  interp->GetPlotter().REDRAW_TRIANGULATION("collision2", collision2, Color_Red, 1.);

  return TCL_OK;
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_DecimatePolygon(const Handle(asiTcl_Interp)& interp,
                                int                          argc,
                                const char**                 argv)
{
#if defined USE_MOBIUS
  if ( argc < 2 )
  {
    return interp->ErrorOnWrongArgs(argv[0]);
  }

  Handle(asiEngine_Model)
    M = Handle(asiEngine_Model)::DownCast( interp->GetModel() );

  const double eps = Atof(argv[1]);
  //
  interp->GetProgress().SendLogMessage(LogNotice(Normal) << "Ramer�Douglas�Peucker with epsilon = %1."
                                                         << eps);

  /* =====================
   *  Get the target face.
   * ===================== */

  Handle(asiAlgo_AAG) G = M->GetPartNode()->GetAAG();
  //
  if ( G.IsNull() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Part's AAG is null.");
    return TCL_ERROR;
  }

  // Access selected faces (if any).
  asiAlgo_Feature selected;
  //
  asiEngine_Part partApi(M, (cmdMobius::cf && cmdMobius::cf->ViewerPart) ? cmdMobius::cf->ViewerPart->PrsMgr() 
                                                                         : nullptr);
  //
  if ( !cmdMobius::cf.IsNull() )
  {
    partApi.GetHighlightedFaces(selected);
  }

  int fid = 0;
  TCollection_AsciiString fidStr;
  if ( interp->GetKeyValue(argc, argv, "fid", fidStr) )
  {
    fid = fidStr.IntegerValue();
  }

  if ( fid >= 1 )
  {
    selected.Add(fid);
  }

  if ( !(selected.Extent() == 1) )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Please, select exactly one face to proceed with this command.");
    return TCL_ERROR;
  }

  const TopoDS_Face& face = G->GetFace( selected.GetMinimalMapped() );

  // Only planar faces are supported.
  Handle(Geom_Plane) plane;
  //
  if ( !asiAlgo_Utils::IsPlanar(face, plane, false) )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "The target face should be planar.");
    return TCL_ERROR;
  }

  /* =====================
   *  Discretize the face.
   * ===================== */

  TIMER_NEW
  TIMER_GO

  // Find out which wire is the outer one.
  TopoDS_Wire ow = asiAlgo_Utils::ComputeOuterWire(face);

  // Construct a new discrete part.
  t_ptr<geom_PolygonPart> mbPart = new geom_PolygonPart;

  // Discretize wires.
  for ( TopExp_Explorer exp(face.Oriented(TopAbs_FORWARD), TopAbs_WIRE); exp.More(); exp.Next() )
  {
    const TopoDS_Wire& w = TopoDS::Wire( exp.Current() );

    TopoDS_Wire polyWire;

    asiAlgo_ConvertCurve::Convert2Polyline(w, polyWire);

    // Construct a new polygon.
    t_ptr<geom_Polygon> mbPolygon = new geom_Polygon;

    // Turn the polygonal wire into a Mobius polygon.
    for ( BRepTools_WireExplorer wexp(polyWire); wexp.More(); wexp.Next() )
    {
      const TopoDS_Vertex& V = wexp.CurrentVertex();
      gp_Pnt               P = BRep_Tool::Pnt(V);

      // Project `P` onto a plane.
      double u, v;
      gp_Pln pln = plane->Pln();
      ElSLib::Parameters(pln, P, u, v);

      // Populate the polygon.
      mbPolygon->AddPole( t_uv(u, v) );
    }

    // Apply RDP.
    mbPolygon = mbPolygon->Simplify(eps);

    // Set to part.
    if ( w.IsPartner(ow) )
    {
      mbPart->SetOuterLoop(mbPolygon);
    }
    else
    {
      mbPart->AddInnerLoop(mbPolygon);
    }
  }

  // Initialize optional properties.
  mbPart->SetName( "FACE_" + asiAlgo_Utils::Str::ToString( selected.GetMinimalMapped() ) );

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Polygonize & simplify")

  // Draw.
  interp->GetPlotter().DRAW_SHAPE(cascade::GetOpenCascadeFace(mbPart, plane), Color_Default, 1., false, "polygonalPart");

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_DecomposePolygon(const Handle(asiTcl_Interp)& interp,
                                 int                          argc,
                                 const char**                 argv)
{
#if defined USE_MOBIUS
  Handle(asiEngine_Model)
    M = Handle(asiEngine_Model)::DownCast( interp->GetModel() );

  interp->GetProgress().SendLogMessage(LogNotice(Normal) << "Decomposing with the PolyPartition algorithm.");

  /* =====================
   *  Get the target face.
   * ===================== */

  Handle(asiAlgo_AAG) G = M->GetPartNode()->GetAAG();
  //
  if ( G.IsNull() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Part's AAG is null.");
    return TCL_ERROR;
  }

  // Access selected faces (if any).
  asiAlgo_Feature selected;
  //
  asiEngine_Part partApi(M, (cmdMobius::cf && cmdMobius::cf->ViewerPart) ? cmdMobius::cf->ViewerPart->PrsMgr() 
                                                                         : nullptr);
  //
  if ( !cmdMobius::cf.IsNull() )
  {
    partApi.GetHighlightedFaces(selected);
  }

  int fid = 0;
  TCollection_AsciiString fidStr;
  if ( interp->GetKeyValue(argc, argv, "fid", fidStr) )
  {
    fid = fidStr.IntegerValue();
  }

  if ( fid >= 1 )
  {
    selected.Add(fid);
  }

  if ( !(selected.Extent() == 1) )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Please, select exactly one face to proceed with this command.");
    return TCL_ERROR;
  }

  const TopoDS_Face& face = G->GetFace( selected.GetMinimalMapped() );

  // Only planar faces are supported.
  Handle(Geom_Plane) plane;
  //
  if ( !asiAlgo_Utils::IsPlanar(face, plane, false) )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "The target face should be planar.");
    return TCL_ERROR;
  }

  /* =====================
   *  Discretize the face.
   * ===================== */

  // Find out which wire is the outer one.
  TopoDS_Wire ow = asiAlgo_Utils::ComputeOuterWire(face);

  // Construct a new discrete part.
  t_ptr<geom_PolygonPart> mbPart = new geom_PolygonPart;

  polygon::Decompose decompose( interp->GetProgress(),
                                interp->GetPlotter() );

  std::vector< t_ptr<geom_Polygon> > result;

  // Discretize wires.
  for ( TopExp_Explorer exp(face.Oriented(TopAbs_FORWARD), TopAbs_WIRE); exp.More(); exp.Next() )
  {
    const TopoDS_Wire& w = TopoDS::Wire( exp.Current() );

    if ( !w.IsPartner(ow) )
      continue;

    TopoDS_Wire polyWire;

    asiAlgo_ConvertCurve::Convert2Polyline(w, polyWire);

    // Construct a new polygon.
    t_ptr<geom_Polygon> mbPolygon = new geom_Polygon;

    // Turn the polygonal wire into a Mobius polygon.
    for ( BRepTools_WireExplorer wexp(polyWire); wexp.More(); wexp.Next() )
    {
      const TopoDS_Vertex& V = wexp.CurrentVertex();
      gp_Pnt               P = BRep_Tool::Pnt(V);

      // Project `P` onto a plane.
      double u, v;
      gp_Pln pln = plane->Pln();
      ElSLib::Parameters(pln, P, u, v);

      // Populate the polygon.
      mbPolygon->AddPole( t_uv(u, v) );
    }

    // Apply RDP.
    double eps = 0.;
    //
    if ( interp->GetKeyValue(argc, argv, "eps", eps) )
    {
      mbPolygon = mbPolygon->Simplify(eps);
    }

    if ( !decompose( mbPolygon, result, interp->HasKeyword(argc, argv, "idle") ) )
    {
      interp->GetPlotter().DRAW_SHAPE(cascade::GetOpenCascadeFace(mbPolygon), Color_Red, 1., true, "faulty");

      PRINT_ERROR("Cannot decompose a polygon into convex pieces.");
    }
  }

  // Draw.
  for ( const auto& res : result )
  {
    interp->GetPlotter().DRAW_SHAPE(cascade::GetOpenCascadeFace(res), Color_Default, 1., true, "pgon");
  }

  // Return the number of decomposed polygons.
  (*interp) << (int) ( result.size() );

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_ConvexNFP(const Handle(asiTcl_Interp)& interp,
                          int                          argc,
                          const char**                 argv)
{
#if defined USE_MOBIUS
  TopoDS_Face faceA = ::GetSelectedFace(interp, "fid", argc, argv);
  TopoDS_Face faceB;
  //
  if ( faceA.IsNull() )
  {
    faceA = ::GetSelectedFace(interp, "fidA", argc, argv);
    faceB = ::GetSelectedFace(interp, "fidB", argc, argv);
  }

  // Diagnostic draw.
  const bool doDraw = interp->HasKeyword(argc, argv, "draw");

  // Initial angle of A.
  double initAngDeg = 0.;
  //
  interp->GetKeyValue(argc, argv, "initAng", initAngDeg);

  // Angle of rotation for B.
  double angDeg = 0.;
  interp->GetKeyValue(argc, argv, "ang", angDeg);

  // Whether direct Minkowski is requested.
  const bool minkowski = interp->HasKeyword(argc, argv, "minkowski");

  // Reference shift for B.
  std::optional<t_uv> refShiftB;
  int                 refShiftBIdx = -1;
  //
  if ( interp->HasKeyword(argc, argv, "refShiftB", refShiftBIdx) )
  {
    const double u = atof(argv[++refShiftBIdx]);
    const double v = atof(argv[++refShiftBIdx]);
    //
    refShiftB = t_uv(u, v);
  }

  // Get polygon A.
  t_ptr<geom_Polygon>
    A = ::ConvertFaceToPolygon( TopoDS::Face( faceA.Oriented(TopAbs_FORWARD) ),
                                interp->GetProgress() );
  ////
  //t_uv T = A->GetPoles()[0];
  //T = T.Inverted();
  ////
  A = A->CopyRotated(initAngDeg);

  // Prepare the polygon B.
  t_ptr<geom_Polygon> B;
  //
  if ( faceB.IsNull() )
  {
    // Let B be a copy of A.
    B = A->CopyRotated(angDeg);

    if ( refShiftB.has_value() )
      B->Move(*refShiftB);

    interp->GetPlotter().REDRAW_SHAPE("B_orig",
                                       cascade::GetOpenCascadeFace(B),
                                       Color_DarkGray, 1, true);
  }
  else
  {
    B = ::ConvertFaceToPolygon( TopoDS::Face( faceB.Oriented(TopAbs_FORWARD) ),
                                interp->GetProgress() );
    //
    //t_uv T = B->GetPoles()[0];

    //T = T.Inverted();
    ////
    if ( refShiftB.has_value() )
      B->Move(*refShiftB);
    //
    B = B->CopyRotated(angDeg);

    interp->GetPlotter().REDRAW_SHAPE("B_orig",
                                       cascade::GetOpenCascadeFace(B),
                                       Color_DarkGray, 1, true);
  }

  //t_uv B_ref = B->GetPoles()[ B->GetMinUPoleIdx() ];
  ////
  //if ( refShiftB.has_value() )
  //{
  //  B_ref += *refShiftB;
  //}
  //
  //B->ChangeRefPoint() = B_ref;

  interp->GetPlotter().REDRAW_SHAPE("A_orig",
                                     cascade::GetOpenCascadeFace(A),
                                     Color_DarkGray, 1, true);

  int sleep = 0;
  interp->GetKeyValue(argc, argv, "sleep", sleep);

  // Result.
  t_ptr<geom_Polygon> NFP;

  TIMER_NEW
  TIMER_GO

  // Compute.
  polygon::ConvexNFP computeNFP( interp->GetProgress(),
                                 doDraw ? interp->GetPlotter() : nullptr );
  //
  //computeNFP.SetReferenceVectorB(refShiftB);
  //
  if ( !computeNFP(A, B, NFP, minkowski, doDraw, sleep) )
  {
    PRINT_ERROR("Failed to compute a convex NFP.");
    return TCL_ERROR;
  }

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Build convex-polygon NFP")

  interp->GetPlotter().REDRAW_SHAPE("NFP_AB",
                                     cascade::GetOpenCascadeWire(NFP),
                                     Color_Yellow, 1., true);

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_ConvexNFPOpt(const Handle(asiTcl_Interp)& interp,
                             int                          argc,
                             const char**                 argv)
{
#if defined USE_MOBIUS
  TopoDS_Face faceA = ::GetSelectedFace(interp, "fid", argc, argv);

  // Initial angle of A.
  double initAngDeg = 0.;
  //
  interp->GetKeyValue(argc, argv, "initAng", initAngDeg);

  // Diagnostic draw.
  const bool doDraw = interp->HasKeyword(argc, argv, "draw");

  // Get polygon A.
  t_ptr<geom_Polygon>
    A = ::ConvertFaceToPolygon( TopoDS::Face( faceA.Oriented(TopAbs_FORWARD) ),
                                interp->GetProgress() );
  //
  A = A->CopyRotated(initAngDeg);
  ////
  //t_uv T = A->GetPoles()[ A->GetMinUPoleIdx() ];
  //T = T.Inverted();
  ////
  //A->Move(T);

  interp->GetPlotter().REDRAW_SHAPE("A",
                                     cascade::GetOpenCascadeFace(A),
                                     Color_DarkGray, 1, true);

  TIMER_NEW
  TIMER_GO

  t_ptr<geom_Polygon> optA, optB;

  // Compute complementary polygon.
  if ( !polygon::ConvexNFP::OptimizePair( A,
                                          45.,
                                          optA,
                                          optB,
                                          interp->GetProgress(),
                                          doDraw ? interp->GetPlotter() : nullptr ) )
  {
    PRINT_ERROR("Failed to compute a complementary polygon via NFP.");
    return TCL_ERROR;
  }

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Build complementary polygon")

  interp->GetPlotter().REDRAW_SHAPE("optA",
                                     cascade::GetOpenCascadeFace(optA),
                                     Color_White, 1, true);

  interp->GetPlotter().REDRAW_SHAPE("optB",
                                     cascade::GetOpenCascadeFace(optB),
                                     Color_Green, 1, true);

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_DecompNFP(const Handle(asiTcl_Interp)& interp,
                          int                          argc,
                          const char**                 argv)
{
#if defined USE_MOBIUS
  TopoDS_Face faceA = ::GetSelectedFace(interp, "fid", argc, argv);
  TopoDS_Face faceB;
  //
  if ( faceA.IsNull() )
  {
    faceA = ::GetSelectedFace(interp, "fidA", argc, argv);
    faceB = ::GetSelectedFace(interp, "fidB", argc, argv);
  }

  // Diagnostic draw.
  const bool doDraw = interp->HasKeyword(argc, argv, "draw");

  // Fuse algorithm.
  polygon::DecompNFP::FuseAlgo
    fuseAlgo = polygon::DecompNFP::FuseAlgo_Clipper;
  //
  std::string fuseAlgoStr;
  if ( interp->GetKeyValue(argc, argv, "fuseAlgo", fuseAlgoStr) )
  {
    fuseAlgo = polygon::DecompNFP::GetFuseAlgoByName(fuseAlgoStr);
  }

  // Angle of rotation for B.
  double angDeg = 0.;
  interp->GetKeyValue(argc, argv, "ang", angDeg);

  // Simplification with tolerance.
  double simplTol = 1.;
  //
  interp->GetKeyValue(argc, argv, "simplify", simplTol);

  // Get polygon A.
  t_ptr<geom_Polygon>
    A = ::ConvertFaceToPolygon( TopoDS::Face( faceA.Oriented(TopAbs_FORWARD) ),
                                interp->GetProgress() );
  //
  t_uv T = A->GetPoles()[0];
  T = T.Inverted();
  //
  A->Move(T);

  // Prepare the polygon B.
  t_ptr<geom_Polygon> B;
  //
  if ( faceB.IsNull() )
  {
    // Let B be a copy of A.
    B = A->CopyRotated(angDeg);
  }
  else
  {
    B = ::ConvertFaceToPolygon( TopoDS::Face( faceB.Oriented(TopAbs_FORWARD) ),
                                interp->GetProgress() );
    //
    T = B->GetPoles()[0];
    T = T.Inverted();
    //
    B->Move(T);
    B = B->CopyRotated(angDeg);
  }

  if ( simplTol )
  {
    A = A->Simplify(simplTol);
    B = B->Simplify(simplTol);
  }

  interp->GetPlotter().REDRAW_SHAPE("A",
                                     cascade::GetOpenCascadeFace(A),
                                     Color_DarkGray, 1, true);
  //
  interp->GetPlotter().REDRAW_SHAPE("B",
                                     cascade::GetOpenCascadeFace(B),
                                     Color_DarkGray, 1, true);

  int sleep = 0;
  interp->GetKeyValue(argc, argv, "sleep", sleep);

  // Result.
  t_ptr<geom_Polygon> NFP;

  TIMER_NEW
  TIMER_GO

  // Compute.
  polygon::DecompNFP computeNFP( interp->GetProgress(),
                                 doDraw ? interp->GetPlotter() : nullptr );
  //
  computeNFP.SetFuseAlgo(fuseAlgo);
  //
  if ( !computeNFP( A, B, NFP, doDraw, sleep ) )
  {
    PRINT_ERROR("Failed to compute a decomposition-based NFP.");
    return TCL_ERROR;
  }

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Build decomposition NFP")

  if ( !NFP.IsNull() )
    interp->GetPlotter().REDRAW_SHAPE("NFP_AB",
                                       cascade::GetOpenCascadeWire(NFP),
                                       Color_Yellow, 1., true);

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_DecompNFPOpt(const Handle(asiTcl_Interp)& interp,
                             int                          argc,
                             const char**                 argv)
{
#if defined USE_MOBIUS
  TopoDS_Face faceA = ::GetSelectedFace(interp, "fid", argc, argv);

  // Initial angle of A.
  double initAngDeg = 0.;
  //
  interp->GetKeyValue(argc, argv, "initAng", initAngDeg);

  // Diagnostic draw.
  const bool doDraw = interp->HasKeyword(argc, argv, "draw");

  // Get polygon A.
  t_ptr<geom_Polygon>
    A = ::ConvertFaceToPolygon( TopoDS::Face( faceA.Oriented(TopAbs_FORWARD) ),
                                interp->GetProgress() );
  //
  A = A->CopyRotated(initAngDeg);
  ////
  //t_uv T = A->GetPoles()[ A->GetMinUPoleIdx() ];
  //T = T.Inverted();
  ////
  //A->Move(T);

  // Simplify the input polygon to avoid NFP running forever.
  A = A->Simplify(SimplificationDist);

  interp->GetPlotter().REDRAW_SHAPE("A",
                                     cascade::GetOpenCascadeFace(A),
                                     Color_DarkGray, 1, true);

  TIMER_NEW
  TIMER_GO

  t_ptr<geom_Polygon> optA, optB;

  // Compute complementary polygon.
  if ( !polygon::DecompNFP::OptimizePair( A,
                                          optA,
                                          optB,
                                          nullptr,
                                          interp->GetProgress(),
                                          doDraw ? interp->GetPlotter() : nullptr ) )
  {
    PRINT_ERROR("Failed to compute a complementary polygon via NFP.");
    return TCL_ERROR;
  }

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(interp->GetProgress(), "Build complementary polygon")

  interp->GetPlotter().REDRAW_SHAPE("optA",
                                     cascade::GetOpenCascadeFace(optA),
                                     Color_White, 1, true);

  interp->GetPlotter().REDRAW_SHAPE("optB",
                                     cascade::GetOpenCascadeFace(optB),
                                     Color_Green, 1, true);

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_CollidePolygons(const Handle(asiTcl_Interp)& interp,
                                int                          argc,
                                const char**                 argv)
{
#if defined USE_MOBIUS
  if ( argc < 3 )
  {
    return interp->ErrorOnWrongArgs(argv[0]);
  }

  const bool doDraw = interp->HasKeyword(argc, argv, "draw");

  const Handle(ActAPI_IModel)& model = interp->GetModel();

  // Resolve named shapes from the IV.
  Handle(asiData_IVTopoItemNode)
    node_A = Handle(asiData_IVTopoItemNode)::DownCast( model->FindNodeByName(argv[1]) );
  //
  if ( node_A.IsNull() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Cannot find topological object '%1'." << argv[1]);
    return TCL_ERROR;
  }

  Handle(asiData_IVTopoItemNode)
    node_B = Handle(asiData_IVTopoItemNode)::DownCast( model->FindNodeByName(argv[2]) );
  //
  if ( node_B.IsNull() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Cannot find topological object '%1'." << argv[2]);
    return TCL_ERROR;
  }

  // Convert IV shapes to faces.
  TopoDS_Face faceA, faceB;
  {
    TopoDS_Shape shA = node_A->GetShape();
    TopoDS_Shape shB = node_B->GetShape();

    // Accept a face directly or the first face from a compound.
    for ( TopExp_Explorer exp(shA, TopAbs_FACE); exp.More(); exp.Next() )
    { faceA = TopoDS::Face( exp.Current() ); break; }
    //
    for ( TopExp_Explorer exp(shB, TopAbs_FACE); exp.More(); exp.Next() )
    { faceB = TopoDS::Face( exp.Current() ); break; }
  }
  //
  if ( faceA.IsNull() || faceB.IsNull() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "Cannot extract faces from the input shapes.");
    return TCL_ERROR;
  }

  // Convert faces to nest_Parts (outer loop + inner loops).
  t_ptr<nest_Part> partA = ConvertFaceToNestPart(faceA);
  t_ptr<nest_Part> partB = ConvertFaceToNestPart(faceB);

  // Run collision.
  polygon::Collide doCollide( interp->GetProgress(),
                              interp->GetPlotter() );
  //
  std::vector<t_uv> ipts;
  const bool collides = doCollide(partA, partB, ipts);

  interp->GetProgress().SendLogMessage(
    LogInfo(Normal) << "Collision: %1, intersection points: %2."
                    << (collides ? "yes" : "no")
                    << int( ipts.size() ) );

  // Draw shapes and intersection points.
  if ( doDraw )
  {
    interp->GetPlotter().REDRAW_SHAPE("collide_A",
                                       cascade::GetOpenCascadeFace(partA),
                                       Color_White, 1., true);

    interp->GetPlotter().REDRAW_SHAPE("collide_B",
                                       cascade::GetOpenCascadeFace(partB),
                                       Color_Green, 1., true);

    for ( size_t i = 0; i < ipts.size(); ++i )
    {
      gp_Pnt P(ipts[i].U(), ipts[i].V(), 0.);
      //
      interp->GetPlotter().REDRAW_POINT(
        TCollection_AsciiString("ipt_") + int(i), P, Color_Red);
    }
  }

  // Return 1 if collision detected, 0 otherwise.
  *interp << (collides ? 1 : 0);

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

int MOBIUS_POLY_AnimateNFP(const Handle(asiTcl_Interp)& interp,
                           int                          argc,
                           const char**                 argv)
{
#if defined USE_MOBIUS
  const Handle(ActAPI_IModel)& model = interp->GetModel();

  // Read A.
  Handle(asiData_IVTopoItemNode)
    node_A = Handle(asiData_IVTopoItemNode)::DownCast( model->FindNodeByName(argv[1]) );
  //
  if ( node_A.IsNull() )
  {
    PRINT_ERROR("Cannot find topological object with name '%1'." << argv[1]);
    return false;
  }

  // Read B.
  Handle(asiData_IVTopoItemNode)
    node_B = Handle(asiData_IVTopoItemNode)::DownCast( model->FindNodeByName(argv[2]) );
  //
  if ( node_B.IsNull() )
  {
    PRINT_ERROR("Cannot find topological object with name '%1'." << argv[2]);
    return false;
  }

  // Read NFP.
  Handle(asiData_IVTopoItemNode)
    node_NFP = Handle(asiData_IVTopoItemNode)::DownCast( model->FindNodeByName(argv[3]) );
  //
  if ( node_NFP.IsNull() )
  {
    PRINT_ERROR("Cannot find topological object with name '%1'." << argv[3]);
    return false;
  }

  int sleep = 0;
  interp->GetKeyValue(argc, argv, "sleep", sleep);

  // Convert shapes to polygons.
  t_ptr<t_polygon>
    A = cascade::GetMobiusPgonDiscardZ( TopoDS::Face( node_A->GetShape() ) );
  //
  t_ptr<t_polygon>
    B = cascade::GetMobiusPgonDiscardZ( TopoDS::Face( node_B->GetShape() ) );
  //
  t_ptr<t_polygon>
    NFP = cascade::GetMobiusPgonDiscardZ( TopoDS::Face( node_NFP->GetShape() ) );

  // Run animation.
  polygon::AnimateNFP doAnimate( interp->GetProgress(),
                                 interp->GetPlotter() );
  doAnimate(A, B, NFP, sleep);

  return TCL_OK;
#else
  (void) argc;
  (void) argv;

  interp->GetProgress().SendLogMessage(LogErr(Normal) << "Mobius is not available.");

  return TCL_ERROR;
#endif
}

//-----------------------------------------------------------------------------

void cmdMobius::Factory(const Handle(asiTcl_Interp)&      interp,
                        const Handle(Standard_Transient)& data)
{
  static const char* group = "cmdMobius";

  /* ==========================
   *  Initialize UI facilities.
   * ========================== */

  // Get common facilities.
  Handle(asiUI_CommonFacilities)
    passedCF = Handle(asiUI_CommonFacilities)::DownCast(data);
  //
  if ( passedCF.IsNull() )
    interp->GetProgress().SendLogMessage(LogWarn(Normal) << "[cmdMobius] UI facilities are not available. GUI may not be updated.");
  else
    cf = passedCF;

  /* ================================
   *  Initialize Data Model instance.
   * ================================ */

  model = Handle(asiEngine_Model)::DownCast( interp->GetModel() );
  //
  if ( model.IsNull() )
  {
    interp->GetProgress().SendLogMessage(LogErr(Normal) << "[cmdMobius] Data Model instance is null or not of asiEngine_Model kind.");
    return;
  }

  /* ==================
   *  Add Tcl commands.
   * ================== */

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-init",
    //
    "poly-init\n"
    "\n"
    "\t Initializes a mesh from a CAD part.",
    //
    __FILE__, group, MOBIUS_POLY_Init);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-compute-norms",
    //
    "poly-compute-norms\n"
    "\n"
    "\t Computes normal field.",
    //
    __FILE__, group, MOBIUS_POLY_ComputeNorms);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-flip-edges",
    //
    "poly-flip-edges [-force] [-iter <num>]\n"
    "\n"
    "\t Flips triangulation edges for entire model if no facets are selected.\n"
    "\t If two facets with a common edge are selected, the shared edge will be\n"
    "\t flipped unless it's impossible to do. If so, you can still use the '-force'\n"
    "\t flag to relax the angular distortion criteria applied by the flipping operator.\n"
    "\t You might also want to perfom edge flipping iteratively. For that, pass the\n"
    "\t '-iter' flag followed by the number of iterations.",
    //
    __FILE__, group, MOBIUS_POLY_FlipEdges);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-find-adjacent",
    //
    "poly-find-adjacent [-v]\n"
    "\n"
    "\t Finds adjacent triangles for the given one.",
    //
    __FILE__, group, MOBIUS_POLY_FindAdjacent);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-grow-region",
    //
    "poly-grow-region\n"
    "\n"
    "\t Grows region starting from the selected seed facet.",
    //
    __FILE__, group, MOBIUS_POLY_GrowRegion);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-count-ccomps",
    //
    "poly-count-ccomps\n"
    "\n"
    "\t Counts connected components in the active mesh.",
    //
    __FILE__, group, MOBIUS_POLY_CountCComps);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-find-boundary",
    //
    "poly-find-boundary [-draw]\n"
    "\n"
    "\t Finds boundary edges and triangles.",
    //
    __FILE__, group, MOBIUS_POLY_FindBoundary);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-refine-midpoints",
    //
    "poly-refine-midpoints [-minarea <minarea>] [-planar]\n"
    "\t Applies midpoint refinement to each triangle.",
    //
    __FILE__, group, MOBIUS_POLY_RefineMidpoints);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-refine-midedges",
    //
    "poly-refine-midedges [-minarea <minarea>] [-minlen <minlen>] [-planar]\n"
    "\n"
    "\t Refines the input triangles by midedges.",
    //
    __FILE__, group, MOBIUS_POLY_RefineByMidedges);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-collapse-edge",
    //
    "poly-collapse-edge [-force]\n"
    "\n"
    "\t Collapses the edge between the two selected triangles. If the '-force' flag\n"
    "\t is passed, no validity checks are performed on edge collapse.",
    //
    __FILE__, group, MOBIUS_POLY_CollapseEdge);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-collapse-edges",
    //
    "poly-collapse-edges -maxlen <maxlen> [-planar]\n"
    "\n"
    "\t Collapses tiny edges incrementally.",
    //
    __FILE__, group, MOBIUS_POLY_CollapseEdges);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-smooth",
    //
    "poly-smooth [-iter <iter>]\n"
    "\t Smooths triangulation.",
    //
    __FILE__, group, MOBIUS_POLY_Smooth);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-refine-inc",
    //
    "poly-refine-inc [-fine]\n"
    "\t Incrementally refines the named triangulation.",
    //
    __FILE__, group, MOBIUS_POLY_RefineInc);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-check",
    //
    "poly-check\n"
    "\t Checks the basic metrics on the selected triangles, such as area, scaled Jacobian, etc.",
    //
    __FILE__, group, MOBIUS_POLY_Check);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-split-edge",
    //
    "poly-split-edge\n"
    "\n"
    "\t Splits the edge between the two selected triangles.",
    //
    __FILE__, group, MOBIUS_POLY_SplitEdge);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-split-boundary",
    //
    "poly-split-boundary [-draw]\n"
    "\n"
    "\t Splits boundary triangles.",
    //
    __FILE__, group, MOBIUS_POLY_SplitBoundary);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-find-domain-edges",
    //
    "poly-find-domain-edges -domain <id> [-draw]\n"
    "\n"
    "\t Finds edges belonging to the given domain.",
    //
    __FILE__, group, MOBIUS_POLY_FindDomainEdges);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-check-domain-inter",
    //
    "poly-check-domain-inter -domain <id>\n"
    "\n"
    "\t Checks self-intersections in the given domain.",
    //
    __FILE__, group, MOBIUS_POLY_CheckDomainInter);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-check-inter",
    //
    "poly-check-inter\n"
    "\n"
    "\t Checks self-intersections.",
    //
    __FILE__, group, MOBIUS_POLY_CheckInter);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-make-plane",
    //
    "poly-make-plane\n"
    "\n"
    "\t Constructs a plane on the selected facet.",
    //
    __FILE__, group, MOBIUS_POLY_MakePlane);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-orient",
    //
    "poly-orient\n"
    "\t Reorients the active triangulation so it gets more suitable axes frame.",
    //
    __FILE__, group, MOBIUS_POLY_Orient);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-intersect-meshes",
    //
    "poly-intersect-meshes <mesh1> <mesh2>\n"
    "\t Intersects two passed meshes.",
    //
    __FILE__, group, MOBIUS_POLY_IntersectMeshes);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-decimate-polygon",
    //
    "poly-decimate-polygon <eps> [-fid <fid>]\n"
    "\t Decimates a polygonal representation of the passed face.",
    //
    __FILE__, group, MOBIUS_POLY_DecimatePolygon);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-decompose-polygon",
    //
    "poly-decompose-polygon [-fid <fid>] [-eps <eps>] [-idle]\n"
    "\t Decomposes a polygonal representation of the passed face into convex subpolygons.",
    //
    __FILE__, group, MOBIUS_POLY_DecomposePolygon);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-convex-nfp",
    //
    "poly-convex-nfp [-fid <fid> | -fidA <fid> -fidB <fid>] [-refShiftB <u> <v>] [-ang <angDeg>] [-draw]\n"
    "\t Builds a convex-shape NFP for the active polygon with (rotated) itself or another polygon.",
    //
    __FILE__, group, MOBIUS_POLY_ConvexNFP);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-convex-nfp-opt",
    //
    "poly-convex-nfp-opt -fid <fid> [-draw] [-initAng <angDeg>]\n"
    "\t Builds an optimal complement for the passed polygon.",
    //
    __FILE__, group, MOBIUS_POLY_ConvexNFPOpt);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-decomp-nfp",
    //
    "poly-decomp-nfp [-fid <fid> | -fidA <fid> -fidB <fid>] [-ang <angDeg>] [-draw] [-simplify <tol>] [-fuseAlgo <algo>]\n"
    "\t Builds decomposition-based NFP for the active polygon with (rotated) itself or another polygon.",
    //
    __FILE__, group, MOBIUS_POLY_DecompNFP);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-decomp-nfp-opt",
    //
    "poly-decomp-nfp-opt -fid <fid> [-draw] [-initAng <angDeg>]\n"
    "\t Builds an optimal complement for the passed polygon assuming it's a concave one.",
    //
    __FILE__, group, MOBIUS_POLY_DecompNFPOpt);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-collide-polygons",
    //
    "poly-collide-polygons <nameA> <nameB> [-draw]\n"
    "\t Takes two preloaded polygonal shapes by their names in the\n"
    "\t imperative viewer (use set-as-var to preload) and checks them\n"
    "\t for intersections using the Mobius collision detection. The shapes\n"
    "\t are expected to be planar faces lying in the XOY plane. Returns\n"
    "\t the number of intersection points. Pass '-draw' to visualize\n"
    "\t the intersection points.",
    //
    __FILE__, group, MOBIUS_POLY_CollidePolygons);

  //-------------------------------------------------------------------------//
  interp->AddCommand("poly-animate-nfp",
    //
    "poly-animate-nfp <name_A> <name_B> <name_NFP> [-sleep <sleep>]\n"
    "\t Animates NFP.",
    //
    __FILE__, group, MOBIUS_POLY_AnimateNFP);
}

// Declare entry point PLUGINFACTORY
ASIPLUGIN(cmdMobius)
