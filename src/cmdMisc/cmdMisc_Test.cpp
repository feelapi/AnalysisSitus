//-----------------------------------------------------------------------------
// Created on: 14 May 2022 (*)
//-----------------------------------------------------------------------------
// Copyright (c) 2022-present, Sergey Slyadnev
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

// cmdMisc includes
#include <cmdMisc.h>

//-----------------------------------------------------------------------------

#include <BRepOffsetAPI_MakeOffset.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <asiAlgo_DivideByContinuity.h>

#include <asiAlgo_BaseCloud.h>
#include <asiAlgo_BuildConvexHull.h>
#include <asiAlgo_QuickHull2d.h>

#if defined USE_MOBIUS
  #include <mobius/poly_Mesh.h>
  using namespace mobius;
#endif

#include <BRepTools.hxx>
#include <Geom2d_Line.hxx>
#include <Geom2dAPI_InterCurveCurve.hxx>
#include <BRepBuilderAPI_NurbsConvert.hxx>
#include <GeomConvert.hxx>
#include <ShapeFix_Wire.hxx>
#include <BOPAlgo_Builder.hxx>
#include <NCollection_UBTreeFiller.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_Sewing.hxx>

#include <IGESControl_Reader.hxx>
#include <BOPAlgo_PaveFiller.hxx>
#include <BOPAlgo_Builder.hxx>
#include <ShapeAnalysis_Curve.hxx>

#include <GC_MakeArcOfCircle.hxx>

#include <asiAlgo_GcsGeo.h>
#include <asiAlgo_Gcs.h>

using namespace gcs;

#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <GeomAPI_ProjectPointOnSurf.hxx>
#include <BRepClass_FaceClassifier.hxx>
#include <BRep_Builder.hxx>
#include <IMeshTools_Parameters.hxx>
#include <BRepMesh_IncrementalMesh.hxx>

// Helper to encapsulate the proper topological and parametric description of an internal vertex
// Force-project the input vertex using GeomAPI, and obtain it's surface parametrization
//
TopoDS_Vertex Face_AddInternalVertex(TopoDS_Face aFace, TopoDS_Vertex iVertex)
{
  Handle(Geom_Surface)       aSurf = BRep_Tool::Surface(aFace);
  gp_Pnt                     vPnt  = BRep_Tool::Pnt(iVertex);
  GeomAPI_ProjectPointOnSurf aProjection(vPnt, aSurf);
  if (!aProjection.IsDone())
    return TopoDS_Vertex();
  BRepClass_FaceClassifier pOnFaceClassifier(aFace, vPnt, 1E-4, false);
  if (aProjection.IsDone())
  {
    if (aProjection.NbPoints() > 0)
    {
      double u, v;
      aProjection.Parameters(1, u, v);
      TopoDS_Vertex V(BRepBuilderAPI_MakeVertex(aProjection.Point(1)));
      V.Orientation(TopAbs_INTERNAL);
      BRep_Builder().UpdateVertex(V, u, v, aFace, Precision::Confusion());
      //aFace.Free(true);
      BRep_Builder().Add(aFace, V);
      return V;
    }
    else
      return TopoDS_Vertex();
  }
  else
    return TopoDS_Vertex();
}

#include <math_Jacobi.hxx>

//-----------------------------------------------------------------------------

int MISC_Test(const Handle(asiTcl_Interp)& interp,
              int                          argc,
              const char**                 argv)
{
  math_Matrix A(1, 3, 1, 3, 0.);
  //
  A(1, 1) = 3.;  A(1, 2) = 1.;
  A(2, 1) = 1.;  A(2, 2) = 3.;
  A(3, 3) = 5.;

  math_Jacobi eigen(A);
  //
  if ( !eigen.IsDone() )
    return 1;

  const math_Vector& values  = eigen.Values();
  const math_Matrix& vectors = eigen.Vectors();

  for ( int k = 1; k <= 3; ++k )
  {
    std::cout << "lambda = " << values(k) << " : ";
    //
    for ( int row = 1; row <= 3; ++row )
      std::cout << vectors(row, k) << " ";

    std::cout << std::endl;
  }

  return TCL_OK;
}

//-----------------------------------------------------------------------------

void cmdMisc::Commands_Test(const Handle(asiTcl_Interp)&      interp,
                            const Handle(Standard_Transient)& cmdMisc_NotUsed(data))
{
  static const char* group = "cmdMisc";

  interp->AddCommand("misc-test", "Test anything.", __FILE__, group, MISC_Test);
}
