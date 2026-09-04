//-----------------------------------------------------------------------------
// Created on: 23 March 2025
//-----------------------------------------------------------------------------
// Copyright (c) 2025-present, Sergey Kiselev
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
#include "asiAlgo_ComputeOutline.h"

// Active Data includes
#include <ActAPI_IAlgorithm.h>

// asiAlgo includes
#include "asiAlgo_Utils.h"
#include "asiAlgo_BVHFacets.h"
#include "asiAlgo_FeatureFaces.h"
#include "asiAlgo_HitFacet.h"
#include "asiAlgo_HlrPreciseAlgo.h"
#include "asiAlgo_HlrToShape.h"
#include "asiAlgo_Timer.h"

// OCCT includes
#include <BRepGProp.hxx>
#include <BOPAlgo_PaveFiller.hxx>
#include <BOPAlgo_Tools.hxx>
#include <BOPDS_DS.hxx>
#include <BOPDS_PDS.hxx>
#include <BRep_Builder.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepLib.hxx>
#include <BRepMesh_ShapeTool.hxx>
#include <GCPnts_AbscissaPoint.hxx>
#include <GCPnts_TangentialDeflection.hxx>
#include <GCPnts_UniformAbscissa.hxx>
#include <GeomAPI_Interpolate.hxx>
#include <Geom2dAPI_InterCurveCurve.hxx>
#include <Geom_Ellipse.hxx>
#include <GProp_GProps.hxx>
#include <HLRBRep_Data.hxx>
#include <HLRBRep_PolyAlgo.hxx>
#include <HLRBRep_PolyHLRToShape.hxx>
#include <NCollection_UBTreeFiller.hxx>
#include <ShapeAnalysis_Curve.hxx>
#include <ShapeFix_Wire.hxx>
#include <TopExp_Explorer.hxx>

// Standard includes
#include <optional>

#define DRAW_DEBUG
#undef DRAW_DEBUG

#ifdef DRAW_DEBUG
  //#define dirCoords 0, 0, 1
  static std::set< int > toDraw = { -1 }; // '-1' to draw all vectors;
                                          // 'empty' to skip drawing;
                                          // 'custom indices' to draw vectors for specific edges.

  #define DRAW_INDEX toDraw.count( edgeData->index )
  #define DRAW_ALL   toDraw.count(-1)

  // #define INCLUDE_HIDDEN_LINES

  static std::vector< std::pair< gp_Pnt, gp_Vec > > debugInfoVec_Shift = {};
  static std::vector< std::pair< gp_Pnt, gp_Vec > > debugInfoVec_Rays_Red = {};
  static std::vector< std::pair< gp_Pnt, gp_Vec > > debugInfoVec_Rays_Green = {};

  static std::vector< std::pair< gp_Pnt, gp_Vec > > debugInfoVec_Target = {};
  static std::vector< std::pair< gp_Pnt, gp_Vec > > debugInfoVec_Intersected = {};
  static std::vector< std::pair< gp_Pnt, gp_Vec > > debugInfoVec_FromTargetToIntersected = {};

#endif

//-----------------------------------------------------------------------------

#define InterCurveCurveTol   Precision::Confusion()
#define OverlappingTol       Precision::Confusion()
#define BBGap                1.0
#define MinDistForRaycasting 0.1
#define EdgesToWiresTol      m_linearTolerance
#define includeDanglingEdges true

//-----------------------------------------------------------------------------

using namespace asiAlgo;
using namespace asiAlgo::algo;

typedef NCollection_UBTree       < int, Bnd_Box > boxBndTree;
typedef NCollection_UBTreeFiller < int, Bnd_Box > boxBndFiller;

//-----------------------------------------------------------------------------

namespace
{

  void UpdateEdge(const TopoDS_Edge& edge)
  {
    double length    = 0.0;
    int    nbPoints  = 0;
    int    loopStart = 0;
    int    loopEnd   = 0;
    int    loopStep  = 0;

    gp_Pnt pnt;

    bool isForward = true;

    if ( edge.IsNull() )
    {
      return;
    }

    BRepAdaptor_Curve curve( edge );

    // Compute the number of segments dividing length by distance.
    length = GCPnts_AbscissaPoint::Length( curve );
    //
    if ( length < Precision::Confusion() )
      return;

    GCPnts_TangentialDeflection tool( curve,
                                      curve.FirstParameter(), curve.LastParameter(),
                                      5 * M_PI/180, length / 30 );
    //
    if ( tool.NbPoints() < 2 )
    {
      return;
    }

    // Store the results.
    nbPoints = tool.NbPoints();

    isForward = edge.Orientation() == TopAbs_FORWARD;

    loopStart = isForward ? 1 : nbPoints;
    loopStep =  isForward ? 1 : -1;
    loopEnd = ( isForward ? nbPoints : 1 ) + loopStep;

    std::vector<gp_Pnt> edgePts;

    for ( int i = loopStart; i != loopEnd; i += loopStep )
    {
      curve.D0( tool.Parameter( i ), pnt );

      edgePts.push_back( pnt );
    }

    /* Add discretization to the edge. */

    TColgp_Array1OfPnt polyPts( 1, (int) edgePts.size() );
    //
    int polyPtIdx = 1;
    for ( const auto& polyPt : edgePts )
      polyPts.ChangeValue(polyPtIdx++) = polyPt;

    Handle(Poly_Polygon3D) polygon = new Poly_Polygon3D(polyPts);

    // Store edge discretization right in the edge, so we can reuse its polygonal
    // representation later on, e.g., for glTF export.
    BRepMesh_ShapeTool::UpdateEdge(edge, polygon);
  }

  //-----------------------------------------------------------------------------

  inline double getLength(const TopoDS_Shape& shape)
  {
    GProp_GProps props;
    BRepGProp::LinearProperties( shape, props );

    return abs( props.Mass() );
  }

  //-----------------------------------------------------------------------------

  const TopoDS_Shape& build3dCurves(const TopoDS_Shape& shape)
  {
    for ( TopExp_Explorer it( shape, TopAbs_EDGE ); it.More(); it.Next() )
    {
      BRepLib::BuildCurve3d( TopoDS::Edge( it.Current() ) );
    }

    return shape;
  }

  //-----------------------------------------------------------------------------

  bool makeProjection(const TopoDS_Shape&        shape,
                      const gp_Dir&              dir,
                      const asiAlgo_Feature&     featureFaces,
                      TopoDS_Shape&              hlrResult,
                      TopoDS_Shape&              featureFacesResult,
                      Handle(BRepTools_History)& /*history*/)
  {
    gp_Ax2 transform( gp::Origin(), dir );
    HLRAlgo_Projector projector( transform );

    Handle(hlr::PreciseAlgo)
      brep_hlr = new hlr::PreciseAlgo();
    //
    brep_hlr->Add( shape );

    try
    {
      brep_hlr->Projector( projector );
      brep_hlr->Update();
      brep_hlr->Hide();
    }
    catch ( ... )
    {
      return false;
    }

    hlr::HlrToShape shapes( brep_hlr );

    TopoDS_Shape V, V1, VN, VO, VI;

#ifdef INCLUDE_HIDDEN_LINES
    TopoDS_Shape H, H1, HN, HO, HI;
#endif

    try
    {
      V  = build3dCurves( shapes.VCompound       () ); // "hard edges" visible
      V1 = build3dCurves( shapes.Rg1LineVCompound() ); // "smooth edges" visible
      VN = build3dCurves( shapes.RgNLineVCompound() ); // "contour edges" visible
      VO = build3dCurves( shapes.OutLineVCompound() ); // "outline" visible
      VI = build3dCurves( shapes.IsoLineVCompound() ); // "isolines" visible (precise HLR only)

#ifdef INCLUDE_HIDDEN_LINES
      H  = build3dCurves( shapes.HCompound       () ); // "hard edges" hidden
      H1 = build3dCurves( shapes.Rg1LineHCompound() ); // "smooth edges" hidden
      HN = build3dCurves( shapes.RgNLineHCompound() ); // "contour edges" hidden
      HO = build3dCurves( shapes.OutLineHCompound() ); // "outline" hidden
      HI = build3dCurves( shapes.IsoLineHCompound() ); // "isolines" hidden (precise HLR only)
#endif
    }
    catch ( ... )
    {
      return false;
    }

    gp_Trsf T;
    T.SetTransformation( gp_Ax3( transform ) );
    T.Invert();

    TopoDS_Compound visible;
    BRep_Builder().MakeCompound( visible );

    if ( !V.IsNull() )
      BRep_Builder().Add( visible, V );

    if ( !V1.IsNull() )
      BRep_Builder().Add( visible, V1 );

    if ( !VN.IsNull() )
      BRep_Builder().Add( visible, VN );

    if ( !VO.IsNull() )
      BRep_Builder().Add( visible, VO );

    if ( !VI.IsNull() )
      BRep_Builder().Add( visible, VI );

#ifdef INCLUDE_HIDDEN_LINES
    if ( !H.IsNull() )
      BRep_Builder().Add( visible, H );

    if ( !H1.IsNull() )
      BRep_Builder().Add( visible, H1 );

    if ( !HN.IsNull() )
      BRep_Builder().Add( visible, HN );

    if ( !HO.IsNull() )
      BRep_Builder().Add( visible, HO );

    if ( !HI.IsNull() )
      BRep_Builder().Add( visible, HI );
#endif

    // Extract additional lines set of edges.
    TopoDS_Compound FC;
    BRep_Builder().MakeCompound( FC );

    {
      if ( !featureFaces.IsEmpty() )
      {
        Handle(HLRBRep_Data) ds = brep_hlr->DataStructure();

        TopTools_IndexedMapOfShape& dsFaces = ds->FaceMap();

        TopoDS_Compound facesComp;
        BRep_Builder().MakeCompound( facesComp );

        asiAlgo_Feature::Iterator fiter( featureFaces );
        for ( ; fiter.More(); fiter.Next() )
        {
          BRep_Builder().Add( facesComp, dsFaces( fiter.Key() ) );
        }

        TopoDS_Shape FV, FV1, FVN, FVO;

#ifdef INCLUDE_HIDDEN_LINES
         TopoDS_Shape FH, FH1, FHN, FHO;
#endif

        try
        {
          FV  = build3dCurves( shapes.VCompound       ( facesComp ) ); // "hard edges" visible
          FV1 = build3dCurves( shapes.Rg1LineVCompound( facesComp ) ); // "smooth edges" visible
          FVN = build3dCurves( shapes.RgNLineVCompound( facesComp ) ); // "contour edges" visible
          FVO = build3dCurves( shapes.OutLineVCompound( facesComp ) ); // "outline" visible

#ifdef INCLUDE_HIDDEN_LINES
          FH  = build3dCurves( shapes.HCompound       ( facesComp ) ); // "hard edges" hidden
          FH1 = build3dCurves( shapes.Rg1LineHCompound( facesComp ) ); // "smooth edges" hidden
          FHN = build3dCurves( shapes.RgNLineHCompound( facesComp ) ); // "contour edges" hidden
          FHO = build3dCurves( shapes.OutLineHCompound( facesComp ) ); // "outline" hidden
#endif
        }
        catch ( ... )
        {
          return false;
        }

        //
        if ( !FV.IsNull() )
          BRep_Builder().Add( FC, FV );
        //
        if ( !FV1.IsNull() )
          BRep_Builder().Add( FC, FV1 );
        //
        if ( !FVN.IsNull() )
          BRep_Builder().Add( FC, FVN );
        //
        if ( !FVO.IsNull() )
          BRep_Builder().Add( FC, FVO );

#ifdef INCLUDE_HIDDEN_LINES
        if ( !FH.IsNull() )
          BRep_Builder().Add( FC, FH );
        //
        if ( !FH1.IsNull() )
          BRep_Builder().Add( FC, FH1 );
        //
        if ( !FHN.IsNull() )
          BRep_Builder().Add( FC, FHN );
        //
        if ( !FHO.IsNull() )
          BRep_Builder().Add( FC, FHO );
#endif
      }
    }

    hlrResult          = visible.Moved(T);
    featureFacesResult = FC.Moved(T);

    return true;
  }

  //-----------------------------------------------------------------------------

  bool makeProjectionDiscr(const TopoDS_Shape&        shape,
                           const gp_Dir&              dir,
                           const asiAlgo_Feature&     featureFaces,
                           TopoDS_Shape&              hlrResult,
                           TopoDS_Shape&              featureFacesResult,
                           Handle(BRepTools_History)& /*history*/)
  {
    gp_Ax2 transform( gp::Origin(), dir );

    // Prepare projector.
    HLRAlgo_Projector projector( transform );

    // Feed only shells and free (shell-less) faces to the polygonal HLR algorithm.
    // Isolated edges/wires that come along with imported STEP models contribute
    // nothing to a silhouette outline, and they trigger a Standard_RangeError deep
    // inside HLRBRep_PolyAlgo::StoreShell(): when a shape has such "isoled" edges
    // but no isoled triangulated faces, OCCT still allocates
    // HLRAlgo_PolyShellData(0), i.e. NCollection_Array1(1, 0), which raises.
    TopoDS_Compound hlrInput;
    BRep_Builder    bbuilder;
    bbuilder.MakeCompound( hlrInput );
    //
    int numHlrParts = 0;
    //
    for ( TopExp_Explorer sit( shape, TopAbs_SHELL ); sit.More(); sit.Next(), ++numHlrParts )
      bbuilder.Add( hlrInput, sit.Current() );
    //
    for ( TopExp_Explorer fit( shape, TopAbs_FACE, TopAbs_SHELL ); fit.More(); fit.Next(), ++numHlrParts )
      bbuilder.Add( hlrInput, fit.Current() );
    //
    if ( !numHlrParts )
      return false;

    // Prepare polygonal HLR algorithm which is known to be more reliable than
    // the "curved" version of HLR.
    Handle(HLRBRep_PolyAlgo) polyAlgo = new HLRBRep_PolyAlgo;
    //
    try
    {
      polyAlgo->Projector( projector );
      polyAlgo->Load( hlrInput );
      polyAlgo->Update();
    }
    catch ( ... )
    {
      // Sometimes crashes.
      return false;
    }

    // Create topological entities.
    HLRBRep_PolyHLRToShape shapes;
    //
    try
    {
      shapes.Update( polyAlgo );
    }
    catch ( ... )
    {
      // Sometimes crashes.
      return false;
    }

    // V -- visible
    TopoDS_Shape V  = build3dCurves( shapes.VCompound       () ); // "hard edges" visible
    TopoDS_Shape V1 = build3dCurves( shapes.Rg1LineVCompound() ); // "smooth edges" visible
    TopoDS_Shape VN = build3dCurves( shapes.RgNLineVCompound() ); // "contour edges" visible
    TopoDS_Shape VO = build3dCurves( shapes.OutLineVCompound() ); // "outline" visible

#ifdef INCLUDE_HIDDEN_LINES
    // H -- hidden
    TopoDS_Shape H  = build3dCurves( shapes.HCompound       () ); // "hard edges" hidden
    TopoDS_Shape H1 = build3dCurves( shapes.Rg1LineHCompound() ); // "smooth edges" hidden
    TopoDS_Shape HN = build3dCurves( shapes.RgNLineHCompound() ); // "contour edges" hidden
    TopoDS_Shape HO = build3dCurves( shapes.OutLineHCompound() ); // "outline" hidden
#endif

    TopoDS_Compound C;
    BRep_Builder().MakeCompound( C );
    //
    if ( !V.IsNull() )
      BRep_Builder().Add( C, V );
    //
    if ( !V1.IsNull() )
      BRep_Builder().Add( C, V1 );
    //
    if ( !VN.IsNull() )
      BRep_Builder().Add( C, VN );
    //
    if ( !VO.IsNull() )
      BRep_Builder().Add( C, VO );

#ifdef INCLUDE_HIDDEN_LINES
    //
    if ( !H.IsNull() )
      BRep_Builder().Add( C, H );
    //
    if ( !H1.IsNull() )
      BRep_Builder().Add( C, H1 );
    //
    if ( !HN.IsNull() )
      BRep_Builder().Add( C, HN );
    //
    if ( !HO.IsNull() )
      BRep_Builder().Add( C, HO );
#endif

    gp_Trsf T;
    T.SetTransformation( gp_Ax3( transform ) );
    T.Invert();

    // Extract additional lines set of edges.
    TopoDS_Compound FC;
    BRep_Builder().MakeCompound( FC );

    {
      if ( !featureFaces.IsEmpty() )
      {
        TopTools_IndexedMapOfShape fMap;
        TopExp::MapShapes( shape, TopAbs_FACE, fMap );

        TopoDS_Compound facesComp;
        BRep_Builder().MakeCompound( facesComp );

        asiAlgo_Feature::Iterator fiter( featureFaces );
        for ( ; fiter.More(); fiter.Next() )
        {
          BRep_Builder().Add( facesComp, fMap( fiter.Key() ) );
        }

        TopoDS_Shape FV, FV1, FVN, FVO;
        // TopoDS_Shape FH, FH1, FHN, FHO;

        try
        {
          FV  = build3dCurves( shapes.VCompound       ( facesComp ) ); // "hard edges" visible
          FV1 = build3dCurves( shapes.Rg1LineVCompound( facesComp ) ); // "smooth edges" visible
          FVN = build3dCurves( shapes.RgNLineVCompound( facesComp ) ); // "contour edges" visible
          FVO = build3dCurves( shapes.OutLineVCompound( facesComp ) ); // "outline" visible

#ifdef INCLUDE_HIDDEN_LINES
          FH  = build3dCurves( shapes.HCompound       ( facesComp ) ); // "hard edges" hidden
          FH1 = build3dCurves( shapes.Rg1LineHCompound( facesComp ) ); // "smooth edges" hidden
          FHN = build3dCurves( shapes.RgNLineHCompound( facesComp ) ); // "contour edges" hidden
          FHO = build3dCurves( shapes.OutLineHCompound( facesComp ) ); // "outline" hidden
#endif
        }
        catch ( ... )
        {
          return false;
        }

        //
        if ( !FV.IsNull() )
          BRep_Builder().Add( FC, FV );
        //
        if ( !FV1.IsNull() )
          BRep_Builder().Add( FC, FV1 );
        //
        if ( !FVN.IsNull() )
          BRep_Builder().Add( FC, FVN );
        //
        if ( !FVO.IsNull() )
          BRep_Builder().Add( FC, FVO );

#ifdef INCLUDE_HIDDEN_LINES
        //
        if ( !FH.IsNull() )
          BRep_Builder().Add( FC, FH );
        //
        if ( !FH1.IsNull() )
          BRep_Builder().Add( FC, FH1 );
        //
        if ( !FHN.IsNull() )
          BRep_Builder().Add( FC, FHN );
        //
        if ( !FHO.IsNull() )
          BRep_Builder().Add( FC, FHO );
#endif
      }
    }

    hlrResult          =  C.Moved(T);
    featureFacesResult = FC.Moved(T);

    return true;
  }

  //-----------------------------------------------------------------------------

  const bool hasHit(asiAlgo_HitFacet& testAxis,
                    const gp_Pnt&     p,
                    const gp_Dir&     d)
  {
    gp_Lin ray( p, d );

    // Do the intersection test.
    gp_XYZ hit;
    int facetIdx = -1;

    testAxis( ray, facetIdx, hit );

    return facetIdx != -1;
  }


  //-----------------------------------------------------------------------------

  class intersectionInfo
  {
    public:

      intersectionInfo(const int     index,
                       const double& thisParam,
                       const double& otherParam)
        : m_param( thisParam ),
          m_otherIndex( index ),
          m_otherParam( otherParam )
      {
      }

      const double pOnMe() const { return m_param; }
      const double pOnOther() const { return m_otherParam; }

      const int otherI() const { return m_otherIndex; }

    private:

      intersectionInfo() // Let's hide this constructor to make sure that
                         // intersection information always contains
                         // some meaningful data.
        : m_param( 0. ),
          m_otherIndex( -1 ),
          m_otherParam( 0. )
      {
      }

    private:

      double m_param;

      int    m_otherIndex;
      double m_otherParam;

  };

  //-----------------------------------------------------------------------------

  struct sideInfo
  {
    enum HasMaterial
    {
      HasMaterial_Undefined = 0,
      HasMaterial_HasMaterial,
      HasMaterial_NoMaterial
    };

    HasMaterial hasMaterial;

    gp_Pnt shiftP;
    gp_Vec shiftV;

    bool isIntersectionCheckSucceeded;
    bool isIntersectionCheckDone;
    std::vector< std::pair< double, intersectionInfo > > iInfo; // Information about all intersections for the side.

    sideInfo()
      : hasMaterial( HasMaterial_Undefined ),
        isIntersectionCheckSucceeded( true ),
        isIntersectionCheckDone( false )
    {
    }
  };

  //-----------------------------------------------------------------------------

  class edgeInfo : public Standard_Transient
  {
    public:

      enum Status
      {
        Status_Undefined = 0,
        Status_Border,
        Status_Body,
        Status_Dangling
      };

    public:

      int index;

      TopoDS_Edge E;

      sideInfo sideInfo_Left;
      sideInfo sideInfo_Right;

      Bnd_Box box;

      // 3D parameters.
      double f, l;
      Handle(Geom_Curve) C3d;

      // 2D parameters.
      double f2d, l2d;
      Handle(Geom2d_Curve) C2d;

      gp_Pnt2d fP2d, lP2d;

      bool isReversed2d;

      // Information about intersection points of this edge and others.
      std::vector< intersectionInfo > intersected2DParams;

      double rayCastDist;

    public:

      // Constructor.
      edgeInfo(const TopoDS_Edge&        e,
               const Handle(Geom_Plane)& plane,
               const int                 i)
        : Standard_Transient (),
          index( i ),
          E( e )
      {
        // Get bounding boxes.
        {
          BRepBndLib::AddOptimal( E, box, false, false );

          box.SetGap( Max( BBGap, BRep_Tool::Tolerance( E ) ) );

          double xMin, yMin, zMin, xMax, yMax, zMax;
          box.Get( xMin, yMin, zMin, xMax, yMax, zMax );

          rayCastDist = Max( 0.05 * gp_Pnt( xMin, yMin, zMin ).Distance( gp_Pnt( xMax, yMax, zMax ) ), 0.5 );
        }

        // Get edges's parameters in 3D.
        {
          C3d = BRep_Tool::Curve( E, f, l );

          // Default points and vectors.
          gp_Pnt midP;
          gp_Vec midV;

          C3d->D1( ( f + l ) * 0.5, midP, midV );

          if ( midV.Magnitude() < Precision::Confusion() )
          {
            // Try to move along curve to find another place for ray casting.
            GeomAdaptor_Curve adaptor( C3d );

            GCPnts_UniformAbscissa discretizer( adaptor, 21 );

            if ( !discretizer.IsDone() ||
                  discretizer.NbPoints() == 0 )
            {
              return;
            }

            std::vector< double > params;

            const int nbPoints = discretizer.NbPoints();
            //
            for ( int j = 2; j < nbPoints; ++j )
            {
              const double param = discretizer.Parameter(j);

              C3d->D1( param, midP, midV );

              if ( midV.Magnitude() < Precision::Confusion() )
              {
                continue;
              }

              break;
            }
          }

          sideInfo_Left.shiftP  = midP;
          sideInfo_Right.shiftP = midP;

          sideInfo_Left.shiftV  = midV.Rotated( gp_Ax1( midP, plane->Axis().Direction() ), M_PI / 2. ).Normalized();
          sideInfo_Right.shiftV = sideInfo_Left.shiftV.Reversed();
        }

        // Get edges's parameters in 2D.
        {
          Handle(Geom2d_Curve) curve2d = BRep_Tool::CurveOnPlane( E, plane, TopLoc_Location(), f2d, l2d );
          C2d = new Geom2d_TrimmedCurve( curve2d, f2d, l2d );

          C2d->D0( f2d, fP2d );
          C2d->D0( l2d, lP2d );

          isReversed2d = f2d > l2d;
        }
      }

      //-----------------------------------------------------------------------------

      Status Status()
      {
        if ( sideInfo_Left.hasMaterial  == sideInfo::HasMaterial_Undefined ||
             sideInfo_Right.hasMaterial == sideInfo::HasMaterial_Undefined )
        {
          return Status_Undefined;
        }

        if ( sideInfo_Left.hasMaterial  == sideInfo::HasMaterial_NoMaterial &&
             sideInfo_Right.hasMaterial == sideInfo::HasMaterial_NoMaterial )
        {
          return Status_Dangling;
        }

        if ( sideInfo_Left.hasMaterial  == sideInfo::HasMaterial_HasMaterial &&
             sideInfo_Right.hasMaterial == sideInfo::HasMaterial_HasMaterial )
        {
          return Status_Body;
        }

        return Status_Border;
      }
  };

  //-----------------------------------------------------------------------------

#ifdef DRAW_DEBUG
  void drawEdges(const std::vector< Handle(edgeInfo) >& edges,
                 const std::string&                     name,
                 ActAPI_PlotterEntry                    plotter,
                 ActAPI_Color                           color = Color_Pink,
                 const bool                             toSeparate = false)
  {
    if ( edges.empty() )
    {
      return;
    }

    TopoDS_Compound C;

    BRep_Builder bb;
    bb.MakeCompound(C);

    for ( const Handle(edgeInfo)& edge : edges )
    {
      bb.Add( C, edge->E );

      if ( toSeparate )
      {
        std::string nameSep = name;
        nameSep += "_";
        nameSep += std::to_string( edge->index );

        plotter.REDRAW_SHAPE( nameSep.c_str(), edge->E, color );
      }
    }

    if ( !toSeparate )
    {
      plotter.REDRAW_SHAPE( name.c_str(), C, color );
    }
  }

  //-----------------------------------------------------------------------------

  void drawEdges(const std::vector< TopoDS_Edge >& edges,
                 const std::string&                name,
                 ActAPI_PlotterEntry               plotter,
                 ActAPI_Color                      color = Color_Pink)
  {
    if ( edges.empty() )
    {
      return;
    }

    TopoDS_Compound C;

    BRep_Builder bb;
    bb.MakeCompound(C);

    for ( const TopoDS_Edge& edge : edges )
    {
      bb.Add( C, edge );
    }

    plotter.REDRAW_SHAPE( name.c_str(), C, color );
  }

  //-----------------------------------------------------------------------------

  void drawDebugInfoVec(const std::string&                                name,
                        const ActAPI_Color&                               color,
                        const std::vector< std::pair< gp_Pnt, gp_Vec > >& vec,
                        ActAPI_PlotterEntry                               plotter,
                        const bool                                        tips = true,
                        const bool                                        rescale = true)
  {
    if ( vec.empty() )
    {
      return;
    }

    Handle(HRealArray) vecs   = new HRealArray( 0, (int) vec.size() * 3 - 1, 0. );
    Handle(HRealArray) coords = new HRealArray( 0, (int) vec.size() * 3 - 1, 0. );

    int index = 0;

    for ( auto& info : vec )
    {
      coords->ChangeValue(index)     = info.first.X();
      coords->ChangeValue(index + 1) = info.first.Y();
      coords->ChangeValue(index + 2) = info.first.Z();

      vecs->ChangeValue(index)     = info.second.X();
      vecs->ChangeValue(index + 1) = info.second.Y();
      vecs->ChangeValue(index + 2) = info.second.Z();

      index += 3;
    }

    plotter.REDRAW_VECTORS( name.c_str(), coords, vecs, color, tips, rescale );
  }
#endif

  //-----------------------------------------------------------------------------

  class Selector_FindIntersections : public boxBndTree::Selector
  {
    public:

      Selector_FindIntersections(std::vector< Handle(edgeInfo) >& edges,
                                 ActAPI_PlotterEntry              plotter)
        : m_data ( edges ),
          m_targetEdgeInfo ( nullptr ),
          m_plotter ( plotter ),
          m_paramTol( Precision::Confusion() )
      {
      }

      void Define(const Handle(edgeInfo)& info)
      {
        m_targetEdgeInfo = info;
      }

      bool Reject(const Bnd_Box& box) const
      {
        return m_targetEdgeInfo->box.IsOut( box );
      }

      bool Accept(const int& index)
      {
#ifdef DRAW_DEBUG
        const int id = m_targetEdgeInfo->index;
#endif
        // Skip intersections check with the edge which we test.
        if ( m_targetEdgeInfo->index == index - 1 )
        {
          return false;
        }

        return checkIntersection( m_targetEdgeInfo, m_data[ index - 1 ] );
      }

    private:

      bool checkIntersection(Handle(edgeInfo)& edge,
                             Handle(edgeInfo)& otherEdge)
      {
        if ( edge->C2d.IsNull() ||
             otherEdge->C2d.IsNull() )
        {
          return false;
        }

        bool hasIntersections = false;

        try
        {
          OCC_CATCH_SIGNALS

          Geom2dAPI_InterCurveCurve icc( edge->C2d, otherEdge->C2d, InterCurveCurveTol );

          int nbPnts     = icc.NbPoints();
          int nbSegments = icc.NbSegments();

          // They are not intersected with given tolerance.
          if ( nbPnts == 0 && nbSegments == 0 )
          {
            return false;
          }

          // Get the list of intersection parameters of curves.
          const Geom2dInt_GInter& intersector = icc.Intersector();

          // Check point intersections.
          for ( int i = 1; i <= icc.NbPoints(); ++i )
          {
            const IntRes2d_IntersectionPoint& p =
              intersector.Point( i );

            if ( checkParam( p.ParamOnFirst(), p.ParamOnSecond(), edge, otherEdge ) )
            {
              hasIntersections = true;
            }
          }

          // Check segment intersections.
          for ( int i = 1; i <= icc.NbSegments(); ++i )
          {
            const IntRes2d_IntersectionSegment& seg =
              intersector.Segment( i );

            if ( seg.HasFirstPoint() )
            {
              if ( checkParam( seg.FirstPoint().ParamOnFirst(), seg.FirstPoint().ParamOnSecond(), edge, otherEdge ) )
              {
                hasIntersections = true;
              }
            }

            if ( seg.HasLastPoint() )
            {
              if ( checkParam( seg.LastPoint().ParamOnFirst(), seg.LastPoint().ParamOnSecond(), edge, otherEdge ) )
              {
                hasIntersections = true;
              }
            }
          }
        }
        catch ( ... )
        {
          return false;
        }

        return hasIntersections;
      }

      //-----------------------------------------------------------------------------

      bool checkParam(const double      T,
                      const double      otherT,
                      Handle(edgeInfo)& tOwnerEdge,
                      Handle(edgeInfo)& otherEdge)
      {
        // Check that intersection point on the edges.
        const bool isOnEdge1 = tOwnerEdge->isReversed2d ? ( T > tOwnerEdge->l2d - m_paramTol && T < tOwnerEdge->f2d + m_paramTol )
                                                        : ( T > tOwnerEdge->f2d - m_paramTol && T < tOwnerEdge->l2d + m_paramTol );

        const bool isOnEdge2 = otherEdge->isReversed2d ? ( otherT > otherEdge->l2d - m_paramTol && otherT < otherEdge->f2d + m_paramTol )
                                                       : ( otherT > otherEdge->f2d - m_paramTol && otherT < otherEdge->l2d + m_paramTol );

        gp_Pnt2d ownerP, otherP;
        tOwnerEdge->C2d->D0( T, ownerP );
        otherEdge->C2d->D0( otherT, otherP );

        const bool isEdgeEnd1 = ownerP.IsEqual( tOwnerEdge->fP2d, Precision::Confusion() ) || ownerP.IsEqual( tOwnerEdge->lP2d, Precision::Confusion() );
        const bool isEdgeEnd2 = otherP.IsEqual(  otherEdge->fP2d, Precision::Confusion() ) || otherP.IsEqual(  otherEdge->lP2d, Precision::Confusion() );

        if ( ( isOnEdge1 && isOnEdge2 ) && !( isEdgeEnd1 && isEdgeEnd2 ) )
        {
          tOwnerEdge->intersected2DParams.push_back( { otherEdge->index, T, otherT } );

          return true;
        }

        return false;
      }

    public:

      std::vector< Handle(edgeInfo) >& m_data;
      Handle(edgeInfo)                 m_targetEdgeInfo;
      ActAPI_PlotterEntry              m_plotter;
      double                           m_paramTol;

  };

  //-----------------------------------------------------------------------------

  class Selector_FindEdgesConnectedToVertex : public boxBndTree::Selector
  {
    public:

      Selector_FindEdgesConnectedToVertex(TopTools_IndexedDataMapOfShapeListOfShape& v2eMap)
        : m_v2eMap( v2eMap )
      {
      }

      void Define(const int      i,
                  const gp_Pnt&  p,
                  const Bnd_Box& b)
      {
        m_i = i;
        m_p = p;
        m_b = b;

        m_closeIndices.clear();
      }

      bool Reject(const Bnd_Box& box) const
      {
        return m_b.IsOut( box );
      }

      bool Accept(const int& index)
      {
        gp_Pnt point = BRep_Tool::Pnt( TopoDS::Vertex( m_v2eMap.FindKey( index ) ) );

#ifdef DRAW_DEBUG
        std::cout << index << " to " << m_i << " distance = " << m_p.Distance( point ) << std::endl;
#endif

        const bool isClose = m_p.IsEqual( point, Precision::Confusion() );

        if ( isClose )
        {
          m_closeIndices.insert( index );
        }

        return isClose;
      }

    public:

      TopTools_IndexedDataMapOfShapeListOfShape& m_v2eMap;

      int     m_i;
      gp_Pnt  m_p;
      Bnd_Box m_b;

      std::set< int > m_closeIndices;

  };

  //-----------------------------------------------------------------------------

  TopoDS_Shape ConstructWires(const std::vector< TopoDS_Edge >& filteredEdges,
                              const double                      tol)
  {
    TopoDS_Compound WC;

    std::vector< TopoDS_Wire > outlineWiresVec;

    if ( !asiAlgo_Utils::ConnectEdgesToWires( filteredEdges,
                                              false,
                                              outlineWiresVec,
                                              tol )
         || outlineWiresVec.empty() )
    {
      return WC;
    }

//    // Fix wires.
//    for ( auto& W : outlineWiresVec )
//    {
//      TopTools_IndexedMapOfShape wireEdges;
//      TopExp::MapShapes(W, TopAbs_EDGE, wireEdges);
//      //
//      if ( wireEdges.Extent() == 1 )
//        continue;
//
//      std::cout << "Edges in wire: " << wireEdges.Extent() << std::endl;
//
//      ShapeFix_Wire fixWire;
//      fixWire.Load( W );
//
//      fixWire.FixIntersectingEdgesMode() = 1;
//      fixWire.FixSelfIntersectingEdgeMode() = 1;
//      fixWire.FixSelfIntersectionMode() = 1;
//      fixWire.FixSmallMode() = 1;
//
//      if ( fixWire.Perform() )
//      {
//        TopoDS_Wire fixedWire;
//
//        try
//        {
//          fixedWire = fixWire.WireAPIMake();
//        }
//        catch ( ... )
//        {
//          std::cout << "Crash in wire maker used by outline construction algorithm" << std::endl;
//
//          fixedWire.Nullify();
//        }
//
//        if ( !fixedWire.IsNull() )
//          W = fixedWire;
//      }
//    }

    // Extract outlines.

    BRep_Builder bb;
    bb.MakeCompound(WC);

    for ( auto& W : outlineWiresVec )
    {
      bb.Add( WC, W );
    }

    return WC;
  }
}

//-----------------------------------------------------------------------------

asiAlgo_ComputeOutline::asiAlgo_ComputeOutline(const Handle(asiAlgo_AAG)& aag,
                                               ActAPI_ProgressEntry       progress,
                                               ActAPI_PlotterEntry        plotter)
  : ActAPI_IAlgorithm( progress, plotter ),
    m_mode( Mode::Mode_Precise ),
    m_aag( aag ),
    m_linearTolerance( 0.1 ),
    m_history( new BRepTools_History ),
    m_includeDanglingEdges( includeDanglingEdges ),
    m_fillGaps( true ),
    m_fillGapsTolerance( 1. )
{}

//-----------------------------------------------------------------------------

asiAlgo_ComputeOutline::asiAlgo_ComputeOutline(const TopoDS_Shape&  shape,
                                               ActAPI_ProgressEntry progress,
                                               ActAPI_PlotterEntry  plotter)
  : asiAlgo_ComputeOutline( new asiAlgo_AAG( shape, false ), progress, plotter )
{}

//-----------------------------------------------------------------------------

enum checkingModes
{
  checkingModes_NoRayTracingForIntersectedCases = 0,
  checkingModes_RayTracingForIntersectedCases_NoMaterialOnly,
  checkingModes_RayTracingForIntersectedCases_All
};

//-----------------------------------------------------------------------------

void checkSide(asiAlgo_HitFacet&           hitFacets,
               Selector_FindIntersections& treeSelector,
               Handle(edgeInfo)&           edgeData,
               const bool                  isLeft,
               const Handle(Geom_Plane)&   plane,
               bool&                       isSomethingDone,
               const checkingModes         checkingMode,
               ActAPI_ProgressEntry        progress,
               ActAPI_PlotterEntry         plotter)
{
  (void) progress;
  (void) plotter;

  sideInfo& thisSideInfo  = isLeft ? edgeData->sideInfo_Left
                                   : edgeData->sideInfo_Right;

  if ( thisSideInfo.hasMaterial != sideInfo::HasMaterial_Undefined )
  {
    return;
  }

  if ( thisSideInfo.isIntersectionCheckDone == true &&
       thisSideInfo.isIntersectionCheckSucceeded != true )
  {
    thisSideInfo.hasMaterial = sideInfo::HasMaterial_HasMaterial;

    isSomethingDone = true;

    return;
  }

  // Try to get information from the intersected edge.
  std::optional< double > raycastDist;

  const bool hasIntersection = !thisSideInfo.iInfo.empty();

  if ( hasIntersection )
  {
    const intersectionInfo& first = thisSideInfo.iInfo.front().second;

    const Handle(edgeInfo)& intersectedEdge = treeSelector.m_data[ first.otherI() ];

    // Convert intersection 2D point to 3D space.
    gp_Pnt P;

    {
      gp_Pnt2d P2d;

      intersectedEdge->C2d->D0( first.pOnOther(), P2d );

      P = plane->Value( P2d.X(), P2d.Y() );
    }

    // Get the point's parameter on a curve.
    ShapeAnalysis_Curve sac;

    double param = 0.;
    sac.Project( intersectedEdge->C3d, P, Precision::Confusion(), P, param );

    gp_Pnt iP;
    gp_Vec iV;

    intersectedEdge->C3d->D1( param, iP, iV );

#ifdef DRAW_DEBUG
    if ( DRAW_INDEX || DRAW_ALL )
    {
      debugInfoVec_Target.push_back( { thisSideInfo.shiftP, thisSideInfo.shiftV } );
      debugInfoVec_Intersected.push_back( { iP, iV.Normalized() } );
    }
#endif

    gp_Pnt vecP1 = iP;
    gp_Pnt vecP2 = thisSideInfo.shiftP;

    gp_Vec V1( vecP1, vecP2 );

    const bool atLeftSide = iV.AngleWithRef( V1, plane->Axis().Direction() ) > 0.;

    sideInfo::HasMaterial intersectedEdgeMaterial = atLeftSide ? intersectedEdge->sideInfo_Left.hasMaterial
                                                               : intersectedEdge->sideInfo_Right.hasMaterial;

#ifdef DRAW_DEBUG
    if ( DRAW_INDEX || DRAW_ALL )
    {
      debugInfoVec_FromTargetToIntersected.push_back( { vecP1, V1.Reversed().Normalized() } );
    }
#endif

    if ( intersectedEdgeMaterial != sideInfo::HasMaterial_Undefined )
    {
      thisSideInfo.hasMaterial = intersectedEdgeMaterial;

      isSomethingDone = true;

      return;
    }
  }
  else
  {
    raycastDist = edgeData->rayCastDist * 0.5; // 0.5 of edgeData->rayCastDist because aux intersection edge
                                               // has length of 1.0 * edgeData->rayCastDist.
                                               // So, we take a mid point of this edge to cast a ray.
  }

  if ( checkingMode != checkingModes::checkingModes_NoRayTracingForIntersectedCases &&
       thisSideInfo.hasMaterial == sideInfo::HasMaterial_Undefined &&
      !thisSideInfo.iInfo.empty() )
  {
    raycastDist = thisSideInfo.iInfo.front().first * 0.5;
  }

  if ( raycastDist.has_value() )
  {
    if ( *raycastDist < MinDistForRaycasting )
    {
#ifdef DRAW_DEBUG
      progress.SendLogMessage( LogInfo(Normal) << "Too small half dist for %1."
                                               << edgeData->index );
#endif

      {
        thisSideInfo.hasMaterial = sideInfo::HasMaterial_HasMaterial;

        isSomethingDone = true;
      }

      return;
    }
    else
    {
      gp_Pnt rayP = thisSideInfo.shiftP.Translated( thisSideInfo.shiftV.Scaled( *raycastDist ) );

      bool _hasHit = hasHit( hitFacets, rayP, plane->Axis().Direction() ) ||
                     hasHit( hitFacets, rayP, plane->Axis().Direction().Reversed() );

      sideInfo::HasMaterial hasMetarial = _hasHit ? sideInfo::HasMaterial_HasMaterial
                                                  : sideInfo::HasMaterial_NoMaterial;

      if ( ( checkingMode == checkingModes::checkingModes_NoRayTracingForIntersectedCases && !hasIntersection ) ||
           ( checkingMode == checkingModes::checkingModes_RayTracingForIntersectedCases_NoMaterialOnly && hasMetarial == sideInfo::HasMaterial_NoMaterial ) ||
           ( checkingMode == checkingModes::checkingModes_RayTracingForIntersectedCases_All ) )
      {
        thisSideInfo.hasMaterial = hasMetarial;

        isSomethingDone = true;
      }

#ifdef DRAW_DEBUG
      if ( DRAW_INDEX || DRAW_ALL )
      {
        if ( _hasHit )
        {
          debugInfoVec_Rays_Red.push_back( { rayP, plane->Axis().Direction() } );
        }
        else
        {
          debugInfoVec_Rays_Green.push_back( { rayP, plane->Axis().Direction() } );
        }

        debugInfoVec_Shift.push_back( { thisSideInfo.shiftP, thisSideInfo.shiftV.Scaled( *raycastDist ) } );
      }
#endif
    }
  }
}

//-----------------------------------------------------------------------------

bool findRayPositionAtParam(boxBndTree&                 bbTree,
                            Selector_FindIntersections& treeSelector,
                            Handle(edgeInfo)&           edgeData,
                            const gp_Pnt&               shiftPnt,
                            const gp_Vec&               shiftVec,
                            const Handle(Geom_Plane)&   plane,
                            sideInfo&                   sInfo)
{
  // Check if we intersect any other edge.
  TopoDS_Edge shiftEdge;

  try
  {
    shiftEdge = BRepBuilderAPI_MakeEdge( shiftPnt, shiftPnt.Translated( shiftVec ) );
  }
  catch( ... )
  {
    return false;
  }

  double f, l;
  Handle(Geom_Curve) C3d = BRep_Tool::Curve( shiftEdge, f, l );

  if ( C3d.IsNull() )
  {
    return false;
  }

  Handle(edgeInfo) rayShiftEdge = new edgeInfo( shiftEdge, plane, edgeData->index );

  treeSelector.Define( rayShiftEdge );

  bbTree.Select( treeSelector );

  // Fill intersected edges vector info.
  for ( const auto& iInfoRes : rayShiftEdge->intersected2DParams )
  {
    gp_Pnt2d iP;
    rayShiftEdge->C2d->D0( iInfoRes.pOnMe(), iP );

    const double dist = shiftPnt.Distance( plane->Value( iP.X(), iP.Y() ) );

    sInfo.iInfo.push_back( { dist, { iInfoRes.otherI(), iInfoRes.pOnMe(), iInfoRes.pOnOther() } } );
  }

  // Sort it by distance to get closest as first in the vector.

  // Sort vector.
  std::sort( sInfo.iInfo.begin(), sInfo.iInfo.end(),
    [&](const auto& i1, const auto& i2) -> bool {
      return ( i1.first < i2.first );
    });

  const bool hasIntersection = !sInfo.iInfo.empty();

  if ( hasIntersection )
  {
    const auto& iInfo = sInfo.iInfo.front();

    const Handle(edgeInfo)& intersectedEdge = treeSelector.m_data[ iInfo.second.otherI() ];

    // Convert intersection 2D point to 3D space.
    gp_Pnt2d P2d;

    intersectedEdge->C2d->D0( iInfo.second.pOnOther(), P2d );

    gp_Pnt P3d = plane->Value( P2d.X(), P2d.Y() );

    // Get the point's parameter on a curve.
    ShapeAnalysis_Curve sac;

    double t = 0.;
    sac.Project( intersectedEdge->C3d, P3d, Precision::Confusion(), P3d, t );

    gp_Pnt iP;
    gp_Vec iV;

    intersectedEdge->C3d->D1( t, iP, iV );

    // Try to avoid cases with zero length vector.
    if ( iP.IsEqual( shiftPnt, Precision::Confusion() ) )
    {
      return false;
    }
  }

  return true;
}

//-----------------------------------------------------------------------------

void findRayPosition(boxBndTree&                 bbTree,
                     Selector_FindIntersections& treeSelector,
                     Handle(edgeInfo)&           edgeData,
                     const bool                  isLeft,
                     const Handle(Geom_Plane)&   plane)
{
  sideInfo& thisSideInfo = isLeft ? edgeData->sideInfo_Left
                                  : edgeData->sideInfo_Right;

  thisSideInfo.isIntersectionCheckDone      = true;
  thisSideInfo.isIntersectionCheckSucceeded = false;

  // 1. Try to check middle point of the edge.
  {
    const bool isOk = findRayPositionAtParam( bbTree,
                                              treeSelector,
                                              edgeData,
                                              thisSideInfo.shiftP,
                                              thisSideInfo.shiftV.Scaled( edgeData->rayCastDist ),
                                              plane,
                                              thisSideInfo );

    if ( isOk )
    {
      thisSideInfo.isIntersectionCheckSucceeded = true;

      return;
    }
  }

#ifdef DRAW_DEBUG
  const int id = edgeData->index;
#endif

  // 2. Try to move along curve to find another place for ray casting.
  GeomAdaptor_Curve adaptor( edgeData->C3d );

  GCPnts_UniformAbscissa discretizer( adaptor, 21 );

  if ( !discretizer.IsDone() ||
        discretizer.NbPoints() == 0 )
  {
    return;
  }

  std::vector< double > params;

  const int nbPoints = discretizer.NbPoints();
  //
  for ( int i = 2; i < nbPoints; ++i )
  {
    const double param = discretizer.Parameter(i);

    gp_Pnt P;
    gp_Vec V;

    edgeData->C3d->D1( param, P, V );

    if ( V.Magnitude() < Precision::Confusion() )
    {
      continue;
    }

    V = V.Rotated( gp_Ax1( P, plane->Axis().Direction() ), M_PI / 2. ).Normalized().Scaled( edgeData->rayCastDist );

    if ( !isLeft )
    {
      V = V.Reversed();
    }

    const bool isOk = findRayPositionAtParam( bbTree,
                                              treeSelector,
                                              edgeData,
                                              P,
                                              V,
                                              plane,
                                              thisSideInfo );

    if ( isOk )
    {
      thisSideInfo.isIntersectionCheckSucceeded = true;

      thisSideInfo.shiftP = P;
      thisSideInfo.shiftV = V;

      return;
    }
  }

  return;
}

//-----------------------------------------------------------------------------

bool asiAlgo_ComputeOutline::Perform(const gp_Dir&                                dir,
                                     std::vector<Handle(asiAlgo::algo::Outline)>& outlines,
                                     const Mode                                   mode)
{
  TopoDS_Compound outlineWires;

  if ( !Perform( dir, outlineWires, mode ) )
  {
    return false;
  }

  for ( TopExp_Explorer it( outlineWires, TopAbs_WIRE ); it.More(); it.Next() )
  {
    const TopoDS_Wire& W = TopoDS::Wire( it.Current() );

    Handle(Outline) outline = new Outline( W );

    outlines.push_back( outline );
  }

  return true;
}

//-----------------------------------------------------------------------------

bool asiAlgo_ComputeOutline::Perform(const gp_Dir&    _dir,
                                     TopoDS_Compound& outlineWires,
                                     const Mode       mode)
{
  m_history->Clear();

#ifdef DRAW_DEBUG
  debugInfoVec_Shift.clear();
  debugInfoVec_Rays_Red.clear();
  debugInfoVec_Rays_Green.clear();

  debugInfoVec_Target.clear();
  debugInfoVec_Intersected.clear();
  debugInfoVec_FromTargetToIntersected.clear();
#endif

#ifdef dirCoords
  gp_Dir dir( dirCoords );
#else
  gp_Dir dir( _dir );
#endif

  Handle(Geom_Plane) plane = new Geom_Plane( gp_Pnt(), dir );

  m_progress.SendLogMessage(LogInfo(Normal) << "Direction of projection for HLR Outline is: %1."
                                            << asiAlgo_Utils::Json::FromDirAsTuple( dir ) );

  //-----------------------------------------------------------------------------
  // Get faces to project.
  //-----------------------------------------------------------------------------

  TopoDS_Shape targetShape;

  if ( m_domain.IsEmpty() )
  {
    targetShape = m_aag->GetMasterShape();
  }
  else
  {
    TopoDS_Compound comp;

    BRep_Builder bbuilder;
    bbuilder.MakeCompound( comp );

    asiAlgo_Feature::Iterator fiter( m_domain );
    for ( ; fiter.More(); fiter.Next() )
    {
      bbuilder.Add( comp, m_aag->GetFace( fiter.Key() ) );
    }

    targetShape = comp;
  }

  //-----------------------------------------------------------------------------
  // Prepare BVH data structure.
  //-----------------------------------------------------------------------------

  Handle(asiAlgo_BVHFacets) bvh = new asiAlgo_BVHFacets( targetShape );

  // Avoid execution without facets.
  if ( bvh->Size() == 0 )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "Failed to build outline for the shape without facets.");

    return false;
  }

  //-----------------------------------------------------------------------------
  // Build projection.
  //-----------------------------------------------------------------------------

  TopoDS_Shape hlrResult;
  TopoDS_Shape features;

  {
    switch ( mode )
    {
      case Mode_Precise:
      {
        if ( !makeProjection( targetShape, dir, m_facesToExclude, hlrResult, features, m_history ) )
        {
          return false;
        }

        break;
      }
      case Mode_Discrete:
      {
        if ( !makeProjectionDiscr( targetShape, dir, m_facesToExclude, hlrResult, features, m_history ) )
        {
          return false;
        }

        break;
      }
      default:
        break;
    }
  }

#ifdef DRAW_DEBUG
  m_plotter.REDRAW_SHAPE( "hlrResult", hlrResult );
  m_plotter.REDRAW_SHAPE( "features",  features  );
#endif

  //-----------------------------------------------------------------------------
  // Exclude recognized features.
  //-----------------------------------------------------------------------------

  if ( !features.IsNull() )
  {
    BRepAlgoAPI_Cut API;
    asiAlgo_Utils::BooleanCut( hlrResult, features, false, 0.0, API );

    hlrResult = API.Shape();
  }

#ifdef DRAW_DEBUG
  m_plotter.REDRAW_SHAPE( "hlrResult_cut", hlrResult );
#endif

  //-----------------------------------------------------------------------------
  // Extract edges data.
  //-----------------------------------------------------------------------------

  TopTools_ListOfShape shapes;

  int i = 0;

#ifdef DRAW_DEBUG
  std::vector< TopoDS_Edge > skippedSplineEdges, replacedSplineEdges;
#endif

  for ( TopExp_Explorer exp( hlrResult, TopAbs_EDGE ); exp.More(); exp.Next() )
  {
    i++;

    const TopoDS_Edge& E = TopoDS::Edge( exp.Value() );

    // Skip collapsed splines.
    Handle(Geom_BSplineCurve) splC;
    if ( asiAlgo_Utils::IsTypeOf< Geom_BSplineCurve >( E, splC ) && splC->IsClosed() )
    {
      const TColgp_Array1OfPnt& poles = splC->Poles();

      if ( poles.IsEmpty() )
      {
#ifdef DRAW_DEBUG
        skippedSplineEdges.push_back( E );

        std::cout << "edge  " << i << " skipped invalid spline" << std::endl;
#endif
        continue;
      }

      gp_Pnt p1 = poles(1);
      gp_Pnt p2 = poles(2);

      gp_Pnt pL = p2;

      const gp_Vec refV( p1, p2 );

      bool hasAngle = false;

      for ( int pi = 3; pi <= poles.Length(); ++pi )
      {
        const gp_Pnt& curP = poles(pi);

        const gp_Vec curV( p1, curP );

        if ( curV.Magnitude() < Precision::Confusion() )
        {
          continue;
        }

        if ( p1.Distance( curP ) > p1.Distance( pL ) )
        {
          pL = curP;
        }

        if ( refV.Angle( curV ) > Precision::Confusion() )
        {
          hasAngle = true;

          break;
        }
      }

      if ( !hasAngle )
      {
        if ( p1.Distance( pL ) > Precision::Confusion() )
        {
#ifdef DRAW_DEBUG
          replacedSplineEdges.push_back( E );

          std::cout << "edge  " << i << " replaced collapsed spline" << std::endl;
#endif
          TopoDS_Edge newE = BRepBuilderAPI_MakeEdge( p1, pL );

          UpdateEdge( newE );

          shapes.Append( newE );
        }
        else
        {
#ifdef DRAW_DEBUG
          skippedSplineEdges.push_back( E );

          std::cout << "edge  " << i << " skipped collapsed spline" << std::endl;
#endif
        }
      }
    }

    // Replace collapsed ellipses by line.
    Handle(Geom_Ellipse) baseEllipse;

    if ( asiAlgo_Utils::IsTypeOf< Geom_Ellipse >( E, baseEllipse ) )
    {
      const double r1 = baseEllipse->MajorRadius();
      const double r2 = baseEllipse->MinorRadius();

      if ( r1 * 2. < m_linearTolerance ||
           r2 * 2. < m_linearTolerance )
      {
        double f, l;
        Handle(Geom_Curve) curve = BRep_Tool::Curve( E, f, l );

        gp_Pnt fP, lP;

        baseEllipse->D0( f, fP );
        baseEllipse->D0( l, lP );

        if ( fP.Distance( lP ) < m_linearTolerance )
        {
          gp_Pnt mP;
          baseEllipse->D0( ( f + l ) * 0.5, mP );

          if ( fP.Distance( mP ) > Precision::Confusion() )
          {
            TopoDS_Edge newE = BRepBuilderAPI_MakeEdge( fP, mP );

            UpdateEdge( newE );

            shapes.Append( newE );
          }

          continue;
        }
      }
    }

    UpdateEdge( E );

    shapes.Append( E );
  }

#ifdef DRAW_DEBUG
  drawEdges( skippedSplineEdges,   "skippedSplineEdges", m_plotter, Color_Red );
  drawEdges( replacedSplineEdges, "replacedSplineEdges", m_plotter, Color_Orange );
#endif

  //TIMER_NEW
  //TIMER_GO

  BOPAlgo_PaveFiller filler;

  filler.SetArguments( shapes );

  filler.Perform();

  double t1 = 0., t2 = 0.;

  BOPDS_MapOfPaveBlock doneBlocks;

  const BOPDS_PDS& pDS = filler.PDS();

  if ( pDS == nullptr )
  {
    return false;
  }

  std::vector< TopoDS_Edge > topoEdges;

  const int nb = pDS->NbSourceShapes();

  for ( int n = 0; n < nb; ++n )
  {
    const BOPDS_ShapeInfo& si = pDS->ShapeInfo(n);

    if ( si.ShapeType() != TopAbs_EDGE )
    {
      continue;
    }

    if ( pDS->IsNewShape(n) )
      continue;

    if ( !pDS->HasPaveBlocks(n) )
    {
      // Take the initial edge.
      topoEdges.push_back( TopoDS::Edge( pDS->Shape(n) ) );

      continue;
    }

    const BOPDS_ListOfPaveBlock& blocks = pDS->PaveBlocks( n );

    BOPDS_ListOfPaveBlock::Iterator bIter( blocks );
    for ( ; bIter.More(); bIter.Next() )
    {
      Handle(BOPDS_PaveBlock)& block = bIter.Value();

      if ( doneBlocks.Contains( block ) )
      {
        continue;
      }

      block->Range( t1, t2 );

      // To keep only a single instance for a common block.
      if ( pDS->IsCommonBlock( block ) )
      {
        Handle(BOPDS_CommonBlock) common = pDS->CommonBlock( block );

        BOPDS_ListOfPaveBlock::Iterator cIter( common->PaveBlocks() );
        for ( ; cIter.More(); cIter.Next() )
        {
          Handle(BOPDS_PaveBlock)& otherBlock = cIter.Value();

          doneBlocks.Add( otherBlock );
        }
      }

      // Add edge from the block.
      double f, l;
      Handle(Geom_Curve) c3d = BRep_Tool::Curve( TopoDS::Edge( pDS->Shape( block->OriginalEdge() ) ), f, l );

      TopoDS_Edge newE = BRepBuilderAPI_MakeEdge( c3d, t1, t2 );

      UpdateEdge( newE );

      topoEdges.push_back( newE );
    }
  }

  if ( topoEdges.empty() )
  {
    return false;
  }

  std::vector< Handle(edgeInfo) > edges;

#ifdef DRAW_DEBUG
  std::vector< TopoDS_Edge > skippedEdges;
#endif

  i = 0;
  for ( auto& edge : topoEdges )
  {
    double f, l;
    Handle(Geom_Curve) C = BRep_Tool::Curve( edge, f, l );

    double m = ( f + l ) * 0.5;

    // Default points and vectors.
    gp_Pnt fP, mP, lP;

    C->D0( f, fP );
    C->D0( m, mP );
    C->D0( l, lP );

    if ( fP.IsEqual( mP, Precision::Confusion() ) &&
         lP.IsEqual( mP, Precision::Confusion() ) )
    {
#ifdef DRAW_DEBUG
      skippedEdges.push_back( edge );

      std::cout << "edge  " << i << " skipped" << std::endl;
#endif

      continue;
    }

    edges.push_back( new edgeInfo( edge, plane, i++ ) );
  }

  //TIMER_FINISH
  //TIMER_COUT_RESULT_NOTIFIER( m_progress, "BOPAlgo_PaveFiller" )

#ifdef DRAW_DEBUG
  Handle(HRealArray)   coords = new HRealArray  ( 0, (int) edges.size() * 3 - 1, 0. );
  Handle(HStringArray) labels = new HStringArray( 0, (int) edges.size() - 1 );

  int coordIdx = 0;
  int lblIdx = 0;

  for ( Handle(edgeInfo)& edge : edges )
  {
    gp_Pnt midP;
    edge->C3d->D0( ( edge->f + edge->l ) * 0.5, midP );

    coords->ChangeValue(coordIdx)     = midP.X();
    coords->ChangeValue(coordIdx + 1) = midP.Y();
    coords->ChangeValue(coordIdx + 2) = midP.Z();

    TCollection_AsciiString lab = edge->index;
    lab += " [ ";
    lab += getLength( edge->E );
    lab += " ]";

    labels->ChangeValue(lblIdx++) = lab;

    coordIdx += 3;
  }

  m_plotter.REDRAW_LABELS( "initial_indices", coords, labels, Color_White );
  drawEdges( edges, "initial_edges", m_plotter );
  drawEdges( skippedEdges, "skippedEdges", m_plotter, Color_Red );
#endif

  //-----------------------------------------------------------------------------
  // Resolve rays positions.
  //-----------------------------------------------------------------------------

  boxBndTree   bbTree;
  boxBndFiller treeFiller( bbTree );

  Selector_FindIntersections treeSelector( edges, m_plotter );

  for ( Handle(edgeInfo)& edgeData : edges )
  {
    treeFiller.Add( edgeData->index + 1, edgeData->box );
  }

  treeFiller.Fill();

  for ( Handle(edgeInfo)& edgeData : edges )
  {
#ifdef DRAW_DEBUG
    const int id = edgeData->index;
#endif

    // Left side.
    findRayPosition( bbTree, treeSelector, edgeData, true, plane );

    // Right side.
    findRayPosition( bbTree, treeSelector, edgeData, false, plane );
  }

  //-----------------------------------------------------------------------------
  // Filter edges using ray-casting.
  //-----------------------------------------------------------------------------

  asiAlgo_HitFacet hitFacets( bvh );

  // Try to recognize edges status - 'border' or 'body'.
  bool isSomethingDone = false;

  std::vector< checkingModes > modes = {
    checkingModes::checkingModes_NoRayTracingForIntersectedCases,
    checkingModes::checkingModes_RayTracingForIntersectedCases_NoMaterialOnly,
    checkingModes::checkingModes_RayTracingForIntersectedCases_All,
  };

  for ( const auto& checkingMode : modes )
  {
    do
    {
      isSomethingDone = false;

      for ( Handle(edgeInfo)& edgeData : edges )
      {
#ifdef DRAW_DEBUG
        const int id = edgeData->index;
#endif

        if ( edgeData->Status() != edgeInfo::Status_Undefined )
        {
          continue;
        }

        // Check left side.
        checkSide( hitFacets, treeSelector, edgeData, true, plane, isSomethingDone, checkingMode, m_progress, m_plotter );

        // Check right side.
        checkSide( hitFacets, treeSelector, edgeData, false, plane, isSomethingDone, checkingMode, m_progress, m_plotter );
      }
    }
    while( isSomethingDone );
  }

#ifdef DRAW_DEBUG

  drawDebugInfoVec( "shift",      Color_Magenta, debugInfoVec_Shift,      m_plotter, true, false );
  drawDebugInfoVec( "rays_Hit",   Color_Red,     debugInfoVec_Rays_Red,   m_plotter );
  drawDebugInfoVec( "rays_Empty", Color_Green,   debugInfoVec_Rays_Green, m_plotter );

  drawDebugInfoVec( "target",        Color_Blue,   debugInfoVec_Target,                  m_plotter );
  drawDebugInfoVec( "intersected",   Color_Yellow, debugInfoVec_Intersected,             m_plotter );
  drawDebugInfoVec( "toIntersected", Color_Orange, debugInfoVec_FromTargetToIntersected, m_plotter, true, false );

  std::vector< Handle(edgeInfo) > totallyGoodEdges;
  std::vector< Handle(edgeInfo) > totallyBadEdges;
  std::vector< Handle(edgeInfo) > danglingEdges;
  std::vector< Handle(edgeInfo) > otherEdges;

  {
    for ( Handle(edgeInfo)& edgeData : edges )
    {
      if ( edgeData->Status() == edgeInfo::Status_Body )
      {
        totallyBadEdges.push_back( edgeData );
      }
      else if ( edgeData->Status() == edgeInfo::Status_Border )
      {
        totallyGoodEdges.push_back( edgeData );
      }
      else if ( edgeData->Status() == edgeInfo::Status_Dangling )
      {
        danglingEdges.push_back( edgeData );
      }
      else
      {
        otherEdges.push_back( edgeData );
      }
    }
  }

  drawEdges( danglingEdges,    "dangling",         m_plotter, Color_Maroon );
  drawEdges( otherEdges,       "other",            m_plotter, Color_Yellow );
  drawEdges( totallyBadEdges,  "totallyBadEdges",  m_plotter, Color_Red    );
  drawEdges( totallyGoodEdges, "totallyGoodEdges", m_plotter, Color_Green  );
#endif

  // Do we have anything?
  std::vector< TopoDS_Edge > filteredEdges;

  {
    for ( Handle(edgeInfo)& edgeData : edges )
    {
      if ( edgeData->Status() == edgeInfo::Status_Border )
      {
        filteredEdges.push_back( edgeData->E );
      }
      else if ( m_includeDanglingEdges && edgeData->Status() == edgeInfo::Status_Dangling )
      {
        filteredEdges.push_back( edgeData->E );
      }
    }
  }

  if ( filteredEdges.empty() )
  {
    return false;
  }

  //-----------------------------------------------------------------------------
  // Create outlines.
  //-----------------------------------------------------------------------------

  // Connect edges to wires.
  TopoDS_Shape WC = ConstructWires( filteredEdges, EdgesToWiresTol );

#ifdef DRAW_DEBUG
  m_plotter.REDRAW_SHAPE( "wires_before_gap_filling", WC );
#endif

  //-----------------------------------------------------------------------------
  // Post process.
  //-----------------------------------------------------------------------------

  // 1. Fill gaps between 2 close enough vertices for each contour.
  //
  // Note: 'ConstructWires' does not guarantee that vertices' sharing will be fully restored.
  //       That's why we use UB tree here.
  {
    std::vector< TopoDS_Edge > gapsEdges;
#ifdef DRAW_DEBUG
    std::vector< TopoDS_Edge > fillGapsCandidates;
#endif

    boxBndTree   bbTreeV;
    boxBndFiller treeFillerV( bbTreeV );

    TopTools_IndexedDataMapOfShapeListOfShape v2eMap;
    TopExp::MapShapesAndAncestors( WC, TopAbs_VERTEX, TopAbs_EDGE, v2eMap );

    Selector_FindEdgesConnectedToVertex treeSelectorV( v2eMap );

    // Fill the tree.
    gp_Vec trsl( Precision::Confusion(), Precision::Confusion(), Precision::Confusion() );

    {
      TopTools_IndexedDataMapOfShapeListOfShape::Iterator vIter( v2eMap );
      for ( ; vIter.More(); vIter.Next() )
      {
        gp_Pnt point = BRep_Tool::Pnt( TopoDS::Vertex( vIter.Key() ) );

        const int index   = v2eMap.FindIndex( vIter.Key() );
        const Bnd_Box box = Bnd_Box( point.Translated( trsl.Reversed() ), point.Translated( trsl ) );

        treeFillerV.Add( index, box );
      }
    }

    treeFillerV.Fill();

    // Collect all vertices connected only to one edge.
    struct openPnt
    {
      gp_Vec V;
      gp_Pnt P;
      TopoDS_Edge E;
      int I;

      openPnt(const gp_Vec&      v,
              const gp_Pnt&      p,
              const TopoDS_Edge& e,
              const int          i)
        : V(v),
          P(p),
          E(e),
          I(i)
      {}
    };

    std::vector< openPnt > openPnts;

    {
#ifdef DRAW_DEBUG
    Handle(HRealArray)   coords = new HRealArray  ( 0, (int) v2eMap.Extent() * 3 - 1, 0. );
    Handle(HStringArray) labels = new HStringArray( 0, (int) v2eMap.Extent() - 1 );

    int coordIdx = 0;
    int lblIdx = 0;
#endif

      TopTools_IndexedDataMapOfShapeListOfShape::Iterator vIter( v2eMap );
      for ( ; vIter.More(); vIter.Next() )
      {
        gp_Pnt point = BRep_Tool::Pnt( TopoDS::Vertex( vIter.Key() ) );

        const int index   = v2eMap.FindIndex( vIter.Key() );
        const Bnd_Box box = Bnd_Box( point.Translated( trsl.Reversed() ), point.Translated( trsl ) );

        treeSelectorV.Define( index, point, box );

        TopTools_ListOfShape connectedEdges;

        if ( bbTreeV.Select( treeSelectorV ) )
        {
          for ( const int vi : treeSelectorV.m_closeIndices )
          {
            TopTools_ListOfShape::Iterator eIter( v2eMap.FindFromIndex( vi ) );
            for ( ; eIter.More(); eIter.Next() )
            {
              connectedEdges.Append( eIter.Value() );
            }
          }
        }

#ifdef DRAW_DEBUG
        coords->ChangeValue(coordIdx)     = point.X();
        coords->ChangeValue(coordIdx + 1) = point.Y();
        coords->ChangeValue(coordIdx + 2) = point.Z();

        TCollection_AsciiString lab = lblIdx;
        lab += " [ ";
        lab += connectedEdges.Extent();
        lab += " ]";

        labels->ChangeValue(lblIdx++) = lab;

        coordIdx += 3;
#endif

        if ( connectedEdges.Extent() == 1 )
        {
          const TopoDS_Edge& edge = TopoDS::Edge( vIter.Value().First() );

#ifdef DRAW_DEBUG
          fillGapsCandidates.push_back( edge );
#endif

          double first, last;
          Handle(Geom_Curve) curve = BRep_Tool::Curve( edge, first, last );

          gp_Pnt firstP, lastP;
          gp_Vec firstV, lastV;

          curve->D1( first, firstP, firstV );
          curve->D1( last,  lastP,  lastV );

          if ( point.IsEqual( firstP, Precision::Confusion() ) )
          {
            openPnts.push_back( { firstV, firstP, edge, index - 1 } );
          }
          else
          {
            openPnts.push_back( { lastV, lastP, edge, index - 1 } );
          }
        }
      }

#ifdef DRAW_DEBUG
      m_plotter.REDRAW_LABELS( "points_edges", coords, labels, Color_Orange );
#endif
    }

#ifdef DRAW_DEBUG
    drawEdges( fillGapsCandidates, "fillGapsCandidates", m_plotter, Color_Red );
#endif

    // Find out pairs of vertices candidates to fill the gap.
    std::vector< std::set< size_t > > verticesSets( openPnts.size() );
    std::set< size_t > processedIndices;

    for ( size_t vi = 0; vi < openPnts.size(); ++vi )
    {
      if ( processedIndices.count( vi ) )
      {
        continue;
      }

      const gp_Pnt& Pi = openPnts[vi].P;

      for ( size_t vj = 0; vj < openPnts.size(); ++vj )
      {
        if ( vi == vj )
        {
          continue;
        }

        const gp_Pnt& Pj = openPnts[vj].P;

        const double gap = Pi.Distance( Pj );

        if ( gap <= m_fillGapsTolerance )
        {
          verticesSets[vi].insert( vi );
          verticesSets[vi].insert( vj );

          processedIndices.insert( vj );
        }
      }
    }

    // Fill each gap by edge.
    for ( auto& vSet : verticesSets )
    {
      // Take only cases when there are 2 close enough vertices.
      if ( vSet.size() != 2 )
      {
        continue;
      }

      std::set< size_t >::iterator vIt = vSet.begin();

      const size_t& v0 = *vIt++;
      const size_t& v1 = *vIt;

      const gp_Pnt& P0 = openPnts[v0].P;
      const gp_Pnt& P1 = openPnts[v1].P;

      const double gap = P0.Distance( P1 );

      // Skip too small gaps.
      if ( gap <= Precision::Confusion() )
      {
        continue;
      }

      const bool isSameEdge = openPnts[v0].E.IsEqual( openPnts[v1].E );

      if ( isSameEdge )
      {
        continue;
      }

      // Build new edge to fill the gap.
      //
      // Avoid cases when we have zero tangent vectors.
      const bool areZeroVectors = openPnts[v0].V.Magnitude() < gp::Resolution() ||
                                  openPnts[v1].V.Magnitude() < gp::Resolution();

      const bool isDiscrete = mode == Mode_Discrete;

      if ( areZeroVectors || isDiscrete )
      {
#ifdef DRAW_DEBUG
        std::cout << " connecting by line from " << openPnts[v0].I << " to " << openPnts[v1].I << std::endl;

        m_plotter.DRAW_SHAPE( openPnts[v0].E, Color_Red, "connected_by_line" );
        m_plotter.DRAW_SHAPE( openPnts[v1].E, Color_Red, "connected_by_line" );
#endif
        TopoDS_Edge newE = BRepBuilderAPI_MakeEdge( P0, P1 );

        UpdateEdge( newE );

        gapsEdges.push_back( newE );

        continue;
      }

      Handle(TColgp_HArray1OfPnt) hpoints = new TColgp_HArray1OfPnt( 1, 2 );

      hpoints->SetValue( 1, P0 );
      hpoints->SetValue( 2, P1 );

      GeomAPI_Interpolate interPol( hpoints, false, Precision::Confusion() );

      interPol.Load( openPnts[v0].V.Reversed(), openPnts[v1].V.Reversed() );

      interPol.Perform();

      if ( interPol.IsDone() )
      {
        Handle(Geom_BSplineCurve) hcurve = interPol.Curve();

#ifdef DRAW_DEBUG
        std::cout << " connecting by interPol from " << openPnts[v0].I << " to " << openPnts[v1].I << std::endl;

        m_plotter.DRAW_SHAPE( openPnts[v0].E, Color_Red, "connected_by_interPol" );
        m_plotter.DRAW_SHAPE( openPnts[v1].E, Color_Red, "connected_by_interPol" );
#endif
        TopoDS_Edge newE = BRepBuilderAPI_MakeEdge( hcurve, openPnts[v0].P, openPnts[v1].P );

        UpdateEdge( newE );

        gapsEdges.push_back( newE );
      }
    }

#ifdef DRAW_DEBUG
    drawEdges( gapsEdges, "gapsEdges", m_plotter, Color_Pink );
#endif

    // Reconstruct resulting wires including gap edges.
    if ( !gapsEdges.empty() )
    {
      for ( const auto& ge : gapsEdges )
      {
        filteredEdges.push_back( ge );
      }

      WC = ConstructWires( filteredEdges, EdgesToWiresTol );

#ifdef DRAW_DEBUG
      //m_plotter.REDRAW_SHAPE( "wires_after_gap_filling", WC );
#endif
    }
  }

  // Save results.
  if ( WC.IsNull() || WC.ShapeType() != TopAbs_COMPOUND )
  {
    return false;
  }

  outlineWires = TopoDS::Compound( WC );

  return true;
}

//-----------------------------------------------------------------------------

void asiAlgo_ComputeOutline::ExcludeFaces(const asiAlgo_Feature& ids)
{
  m_facesToExclude = ids;
}

//-----------------------------------------------------------------------------

void asiAlgo_ComputeOutline::ExcludeFaces(const TopoDS_Shape& faces)
{
  for ( TopExp_Explorer it( faces, TopAbs_FACE ); it.More(); it.Next() )
  {
    m_facesToExclude.Add( m_aag->GetFaceId( TopoDS::Face( it.Current() ) ) );
  }
}

//-----------------------------------------------------------------------------

void asiAlgo_ComputeOutline::SetDomain(const asiAlgo_Feature& domain)
{
  m_domain = domain;
}

//-----------------------------------------------------------------------------

void asiAlgo_ComputeOutline::SetDomain(const TopoDS_Shape& faces)
{
  for ( TopExp_Explorer it( faces, TopAbs_FACE ); it.More(); it.Next() )
  {
    m_domain.Add( m_aag->GetFaceId( TopoDS::Face( it.Current() ) ) );
  }
}
