//-----------------------------------------------------------------------------
// Created on: 13 October 2025
//-----------------------------------------------------------------------------
// Copyright (c) 2025-present, Sergey Slyadnev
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
#include <asiAlgo_PartHasher.h>

// OpenCascade includes
#include <BRepBndLib.hxx>
#include <BRepGProp.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <GProp_GProps.hxx>
#include <GProp_PrincipalProps.hxx>
#include <math_Jacobi.hxx>
#include <Precision.hxx>

// Standard includes
#include <iomanip>
#include <iostream>
#include <vector>

#define HASH_DELIMETER ":"

//! The handedness measure below this threshold is treated as zero, i.e., the
//! part is qualified as mirror-symmetric.
static const double s_handednessTol = 1.e-6;

//! The relative separation of the eigenvalues below which the principal
//! directions are considered degenerate.
static const double s_eigenSepTol = 1.e-6;

#undef DRAW_DEBUG
#if defined DRAW_DEBUG
  #pragma message("===== warning: DRAW_DEBUG is enabled")
#endif

//-----------------------------------------------------------------------------

namespace
{
  t_asciiString toString(const double val, const int prec = 2)
  {
    std::stringstream stream;
    stream << std::fixed << std::setprecision(prec) << val;
    std::string s = stream.str();

    return s.c_str();
  }
}

//-----------------------------------------------------------------------------

int asiAlgo_PartHasher::computeHandedness(const double charLength) const
{
  /*
    The part is represented by the cloud of its face centers `c[i]` taken with
    the weights `w[i]` equal to the face areas. The cloud is referred to its own
    weighted mean, which is the centroid of the whole boundary surface, so the
    second-order moments accumulated below are the covariance of that cloud:

      I[a,b] = sum_i w[i] * c[i][a] * c[i][b]

    and its eigenvectors `e[1..3]` give the principal directions of the cloud.
    The handedness measure is the product of the third-order moments taken along
    these directions.

    Each `e[k]` is delivered by the eigensolver with an arbitrary sign, and
    `m[k]` changes its sign together with `e[k]`. The frame orientation `f`
    changes its sign as well, hence `C` does not depend on the signs the
    eigensolver happens to pick. A rotation of the part leaves both the moments
    and `f` intact, while a reflection keeps the moments but inverts `f`, thus
    inverting `C`. That is exactly the behavior a handedness term needs.

    The sign of `C` is a convention of this construction: it does not correspond
    to whatever a drawing may call the "left" or the "right" part. Only the
    comparison of two parts carries a meaning.

    Notice that the second-order moments alone can never serve this purpose:
    `I` is an even function of coordinates, so it is literally the same for a
    part and for its mirrored counterpart. An odd power of the projections is
    what makes the difference visible.

    The first-order moment cannot serve either: the cloud is referred to its own
    mean, so `sum_i w[i]*c[i]` vanishes identically. The third order is thus the
    lowest one that is both odd and non-zero.

    Notice also that no pseudo-scalar can be assembled by contracting `I` with
    the third-order moment tensor `M[p,q,r]`: any such contraction pairs the
    antisymmetric Levi-Civita symbol with the indices of `M`, which is fully
    symmetric, and hence nullifies identically. The eigenvectors are therefore
    unavoidable here, and the price to pay is the guard against their
    degeneracy below.

    Read more: https://quaoar.su/blog/page/unique-hashes-for-mirrored-parts
  */

  // The diagnostics are drawn whenever a plotter was passed to the tool: the
  // very fact of passing it is the request to visualize.
  const bool isDraw = !m_plotter.Access().IsNull();

  const TopTools_IndexedMapOfShape& faces = m_aag->GetMapOfFaces();
  //
  if ( faces.IsEmpty() || charLength < Precision::Confusion() )
    return 0;

  // Collect the face centers together with their weights.
  std::vector<gp_XYZ> c;
  std::vector<double> w;
  double              totalArea = 0.;
  //
  for ( int f = 1; f <= faces.Extent(); ++f )
  {
    GProp_GProps faceProps;
    BRepGProp::SurfaceProperties(faces(f), faceProps);

    const double area = faceProps.Mass();

    c.push_back( faceProps.CentreOfMass().XYZ() );
    w.push_back(area);

    totalArea += area;
  }
  //
  if ( totalArea < Precision::Confusion() )
    return 0;
  //
  for ( size_t i = 0; i < w.size(); ++i )
    w[i] /= totalArea;

  // The origin is the weighted mean of the cloud itself. Since the weights are
  // the face areas, that mean is nothing but the centroid of the entire
  // boundary.
  //
  // Notice that the volume properties are deliberately not used here: an open
  // shell or a part which failed to heal into a solid has no reliable volume,
  // while its surface centroid is always well defined.
  gp_XYZ origin;
  //
  for ( size_t i = 0; i < c.size(); ++i )
    origin += w[i]*c[i];

  // Refer the centers to that origin and scale them down by the characteristic
  // size of the part, so that the resulting measure is dimensionless and
  // depends neither on where the part sits in space nor on the units of
  // measurement.
  for ( size_t i = 0; i < c.size(); ++i )
    c[i] = ( c[i] - origin )/charLength;

  // The part is represented here by nothing but the cloud of the weighted face
  // centers, so the cloud itself is drawn, together with the radius vectors
  // connecting it to the center of mass: those vectors are exactly what gets
  // projected onto the principal directions to accumulate the moments. The
  // cloud, the labels and the vectors are drawn as three objects rather than
  // one object per face, so that the diagnostics stay manageable for the parts
  // having hundreds of faces.
  //
  // Notice that this is done before any of the checks below, so that the cloud
  // is available for inspection even when the handedness is not defined.
  if ( isDraw )
  {
    Handle(HRealArray)   coords  = new HRealArray( 0, int( 3*c.size() ) - 1, 0. );
    Handle(HRealArray)   origins = new HRealArray( 0, int( 3*c.size() ) - 1, 0. );
    Handle(HRealArray)   radii   = new HRealArray( 0, int( 3*c.size() ) - 1, 0. );
    Handle(HStringArray) labels  = new HStringArray( 0, int( c.size() ) - 1, "" );
    //
    for ( size_t i = 0; i < c.size(); ++i )
    {
      const gp_XYZ radius = c[i]*charLength;
      const gp_XYZ pos    = origin + radius;

      coords->ChangeValue( int(3*i) + 0 ) = pos.X();
      coords->ChangeValue( int(3*i) + 1 ) = pos.Y();
      coords->ChangeValue( int(3*i) + 2 ) = pos.Z();

      origins->ChangeValue( int(3*i) + 0 ) = origin.X();
      origins->ChangeValue( int(3*i) + 1 ) = origin.Y();
      origins->ChangeValue( int(3*i) + 2 ) = origin.Z();

      radii->ChangeValue( int(3*i) + 0 ) = radius.X();
      radii->ChangeValue( int(3*i) + 1 ) = radius.Y();
      radii->ChangeValue( int(3*i) + 2 ) = radius.Z();

      // The label is the weight, i.e., the fraction of the total area the
      // corresponding face takes.
      t_asciiString label("w=");
      label += ::toString(w[i], 5);

      labels->ChangeValue( int(i) ) = label;
    }

    m_plotter.DRAW_POINT(gp_Pnt(origin), Color_White, "hash_cloudMean");
    m_plotter.DRAW_POINTS(coords, 6.f, false, Color_Yellow, "hash_cloud");
    m_plotter.DRAW_LABELS(coords, labels, Color_White, "hash_cloudLabels");

    // The rescaling is switched off deliberately: `DRAW_VECTORS_AT` would
    // normalize the arrows by the longest one, so that their lengths would no
    // longer correspond to the radius vectors they depict. The orientation
    // tips are not drawn either: all the vectors start at the center of mass,
    // so their sense is evident anyway.
    m_plotter.DRAW_VECTORS(origins, radii, Color_Yellow, false, false, "hash_radii");
  }

  // Accumulate the covariance matrix for the weighted centroids to solve PCA.
  math_Matrix I(1, 3, 1, 3, 0.);
  //
  for ( size_t i = 0; i < c.size(); ++i )
    for ( int a = 1; a <= 3; ++a )
      for ( int b = 1; b <= 3; ++b )
        I(a, b) += w[i]*c[i].Coord(a)*c[i].Coord(b);

  // Dump the covariance so that the eigenvalue problem can be reproduced
  // outside of the tool.
  if ( isDraw )
  {
    std::cout << "Covariance of the face-center cloud (" << c.size() << " faces):\n";
    //
    for ( int a = 1; a <= 3; ++a )
    {
      for ( int b = 1; b <= 3; ++b )
        std::cout << std::scientific << std::setprecision(16) << I(a, b) << " ";

      std::cout << std::endl;
    }
  }

  // Solve eigenvectors.
  math_Jacobi eigen(I);
  //
  if ( !eigen.IsDone() )
  {
    m_progress.SendLogMessage(LogWarn(Normal) << "Handedness is undefined: failed to compute "
                                                 "the principal directions.");
    return 0;
  }

  const math_Vector& eigenValues  = eigen.Values();
  const math_Matrix& eigenVectors = eigen.Vectors();

  // If any two eigenvalues coincide, the corresponding eigenvectors are not
  // unique: they can be arbitrarily rotated in their common plane. The
  // measure would not be reproducible then.
  const double maxEigenValue = Max( Abs( eigenValues(1) ),
                                    Max( Abs( eigenValues(2) ), Abs( eigenValues(3) ) ) );
  //
  if ( maxEigenValue < Precision::Confusion() )
    return 0;
  //
  for ( int a = 1; a <= 3; ++a )
  {
    for ( int b = a + 1; b <= 3; ++b )
    {
      if ( Abs( eigenValues(a) - eigenValues(b) ) < s_eigenSepTol*maxEigenValue )
      {
        m_progress.SendLogMessage(LogInfo(Normal) << "Handedness is undefined: the part has "
                                                     "a symmetry of inertia.");
        return 0;
      }
    }
  }

  gp_XYZ axes[3];
  //
  for ( int k = 0; k < 3; ++k )
    axes[k].SetCoord( eigenVectors(1, k + 1), eigenVectors(2, k + 1), eigenVectors(3, k + 1) );

  // Accumulate the third-order moments along the principal directions. Each
  // moment is normalized by the same sum taken by modulus, so that it becomes
  // a skewness ratio confined to [-1, 1]. Without such normalization, the
  // measure would be a product of three tiny numbers, and no meaningful
  // threshold could be set for it.
  double m[3]    = { 0., 0., 0. };
  double norm[3] = { 0., 0., 0. };
  //
  for ( size_t i = 0; i < c.size(); ++i )
    for ( int k = 0; k < 3; ++k )
    {
      const double proj  = c[i].Dot(axes[k]);
      const double cube  = w[i]*proj*proj*proj;

      m[k]    += cube;
      norm[k] += Abs(cube);
    }
  //
  for ( int k = 0; k < 3; ++k )
  {
    if ( norm[k] < Precision::Confusion() )
      return 0;

    m[k] /= norm[k];
  }

  // The eigensolver yields every principal direction with an arbitrary sign,
  // and the triple it returns is not necessarily right-handed. Flipping any
  // single direction inverts the corresponding moment, so the product of the
  // moments alone is not reproducible. Multiplying it by the orientation of the
  // frame compensates for that: a flipped direction inverts that orientation as
  // well, and the two inversions cancel out. At the same time, a reflection of
  // the part keeps the moments as they are, while the frame orientation is
  // inverted, so the measure still detects the mirroring.
  const double frameOrientation = axes[0].Crossed(axes[1]).Dot(axes[2]) > 0 ? 1. : -1.;

  const double measure = m[0]*m[1]*m[2]*frameOrientation;

  m_progress.SendLogMessage(LogInfo(Normal) << "Handedness measure: %1 (moments %2, %3, %4)."
                                            << measure << m[0] << m[1] << m[2]);

  if ( isDraw )
  {
    // The principal directions are drawn exactly as the eigensolver delivered
    // them, i.e., with the arbitrary signs it happened to pick, so that the
    // diagnostics show the real state of affairs. Notice that these directions
    // belong to the cloud of the face centers and not to the part itself.
    m_plotter.DRAW_AXES( gp_Pnt(origin),
                         gp_Dir(axes[0]),
                         gp_Dir(axes[1]),
                         gp_Dir(axes[2]),
                         0.25*charLength,
                         nullptr,
                         "hash_principalDirs" );

    // Each moment is drawn as a bar laid along its own principal direction,
    // with the length proportional to the magnitude and the color given by the
    // sign: red for positive, blue for negative. Since the moments are the
    // normalized skewness ratios, the length is a fraction of the part size.
    //
    // The bars follow the raw directions on purpose. Should the eigensolver
    // reverse an axis, its bar turns around AND changes color at once, which is
    // precisely the cancellation the measure relies upon.
    for ( int k = 0; k < 3; ++k )
    {
      const double len = Abs( m[k] )*0.5*charLength;
      //
      if ( len < Precision::Confusion() )
        continue;

      const gp_Pnt loc(origin);
      const gp_Dir dir( axes[k] );
      const gp_Ax2 ax(loc, dir);

      BRepPrimAPI_MakeCylinder mkCyl(ax, 0.012*charLength, len);

      TopoDS_Shape bar = mkCyl.Shape();

      t_asciiString name("hash_moment");
      name += (k + 1);

      m_plotter.DRAW_SHAPE(bar, (m[k] > 0) ? Color_Red : Color_Blue, 1.0, false, name);
    }
  }

  // The nearly zero measure means that the part is (nearly) mirror-symmetric,
  // i.e., it is its own mirrored counterpart, so the part has no handedness.
  if ( Abs(measure) < s_handednessTol )
    return 0;

  return (measure > 0) ? 1 : -1;
}

//-----------------------------------------------------------------------------

asiAlgo_PartHasher::asiAlgo_PartHasher(const TopoDS_Shape&  shape,
                                       ActAPI_ProgressEntry progress,
                                       ActAPI_PlotterEntry  plotter)
{
  m_shape    = shape;
  m_progress = progress;
  m_plotter  = plotter;
}

//-----------------------------------------------------------------------------

asiAlgo_PartHasher::asiAlgo_PartHasher(const Handle(asiAlgo_AAG)& aag,
                                       ActAPI_ProgressEntry       progress,
                                       ActAPI_PlotterEntry        plotter)
{
  m_aag      = aag;
  m_shape    = aag->GetMasterShape();
  m_progress = progress;
  m_plotter  = plotter;
}

//-----------------------------------------------------------------------------

t_asciiString
  asiAlgo_PartHasher::operator()(const std::optional<GProp_GProps>& surfaceProps,
                                 const std::optional<GProp_GProps>& volumeProps,
                                 const bool                         mirrorSensitive)
{
  /*
    {num_vertices}:{num_edges}:{num_faces}:{num_shells}:{num_solids}:{surface_area}:{volume}:x{obb_Dx}:y{obb_Dy}:z{obb_Dz}
  */

  if ( m_aag.IsNull() )
  {
    m_aag = new asiAlgo_AAG(m_shape, true);
  }

  t_asciiString res;

  res += m_aag->RequestMapOfVertices().Extent();
  res += HASH_DELIMETER;
  res += m_aag->RequestMapOfEdges().Extent();
  res += HASH_DELIMETER;
  res += m_aag->GetMapOfFaces().Extent();

  // Num. of shells.
  TopTools_IndexedMapOfShape allShells, allSolids;
  TopExp::MapShapes(m_shape, TopAbs_SHELL, allShells);
  TopExp::MapShapes(m_shape, TopAbs_SOLID, allSolids);

  res += HASH_DELIMETER;
  res += allShells.Extent();
  res += HASH_DELIMETER;
  res += allSolids.Extent();

  GProp_GProps surfProps;
  //
  if ( surfaceProps.has_value() )
  {
    surfProps = *surfaceProps;
  }
  else
  {
    BRepGProp::SurfaceProperties(m_shape, surfProps);
  }

  GProp_GProps volProps;
  //
  if ( volumeProps.has_value() )
  {
    volProps = *volumeProps;
  }
  else
  {
    BRepGProp::VolumeProperties(m_shape, volProps);
  }

  res += HASH_DELIMETER;
  res += ::toString( surfProps.Mass() );
  res += HASH_DELIMETER;
  res += ::toString( volProps.Mass() );

  // Find local axes. Notice: inertia axes surprisingly depend on the
  // spatial position of a part: see `azv_clamp.stp` vs `azv_clamp_tilted.stp` as
  // an example.
  gp_Vec partPrincipalX = volProps.PrincipalProperties().ThirdAxisOfInertia();
  gp_Vec partPrincipalZ = volProps.PrincipalProperties().FirstAxisOfInertia();
  //
  gp_Pnt O  = volProps.CentreOfMass();
  gp_Dir Dx = partPrincipalX;
  gp_Dir Dz = partPrincipalZ;

#if defined DRAW_DEBUG
  m_plotter.DRAW_AXES(O,
                      Dx,
                      partPrincipalY,
                      Dz,
                      10,
                      nullptr,
                     "inertia");
#endif

  // Compute the transformation matrix to move from the local reference frame of a part
  // (defined by the inertia axes) to the world axes.
  gp_Ax3 placementAx(O, Dz, Dx);
  gp_Trsf T = asiAlgo_Utils::GetAlignmentTrsf(gp_Ax3( gp::Origin(), gp::DZ() ), placementAx);

  // Apply to the shape.
  TopoDS_Shape locatedShape = m_shape.Moved(T);

#if defined DRAW_DEBUG
  m_plotter.DRAW_SHAPE(locatedShape, "locatedShape");
#endif

  // Compute bbox for the oriented shape.
  Bnd_Box bbox;
  BRepBndLib::Add(locatedShape, bbox, false);

  gp_Pnt minPt = bbox.CornerMin();
  gp_Pnt maxPt = bbox.CornerMax();

  const double dimX = maxPt.X() - minPt.X();
  const double dimY = maxPt.Y() - minPt.Y();
  const double dimZ = maxPt.Z() - minPt.Z();

  res += HASH_DELIMETER;
  res += "x";
  res += ::toString(dimX);
  res += "y";
  res += ::toString(dimY);
  res += "z";
  res += ::toString(dimZ);

  // The handedness term is what makes the hash codes of the mirrored parts
  // different. All the terms above are invariant w.r.t. reflections. Notice
  // that the term is computed even when it is not appended: that is what draws
  // the diagnostics if a plotter is available.
  const double charLength = Sqrt(dimX*dimX + dimY*dimY + dimZ*dimZ);
  //
  const int handedness = this->computeHandedness(charLength);
  //
  if ( mirrorSensitive )
  {
    res += HASH_DELIMETER;
    res += "h";
    res += ( (handedness > 0) ? "+" : ( (handedness < 0) ? "-" : "0" ) );
  }

  return res;
}
