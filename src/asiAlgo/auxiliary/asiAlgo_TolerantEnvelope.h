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

#ifndef asiAlgo_TolerantEnvelope_HeaderFile
#define asiAlgo_TolerantEnvelope_HeaderFile

// asiAlgo includes
#include <asiAlgo.h>

// Active Data includes
#include <ActAPI_IAlgorithm.h>

// OCCT includes
#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>
#include <Poly_Triangulation.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Shape.hxx>

// Standard includes
#include <vector>

//-----------------------------------------------------------------------------

//! \ingroup ASI_MODELING
//!
//! Utility to build the "envelopes" of B-rep tolerances, i.e., the spheres
//! covering the vertices and the tubes surrounding the edges. The radii of
//! these primitives are equal to the tolerance values of the corresponding
//! sub-shapes, hence the constructed meshes give a true-to-scale impression
//! of how much room the tolerances actually occupy in the model. That is
//! something the tolerance-range coloring (see asiAlgo_CheckToler) cannot
//! report: the coloring says which sub-shapes are bad, while the envelopes
//! say how bad they are compared to the neighboring features.
//!
//! The envelopes are returned as triangulations and not as B-rep primitives
//! on purpose: a model with a few thousand vertices would otherwise end up
//! with a few thousand solids to facet.
class asiAlgo_TolerantEnvelope : public ActAPI_IAlgorithm
{
public:

  //! The kinds of envelopes to construct. We deliberately exclude faces from
  //! consideration as their tolerances are rarely meaningful.
  enum Mode
  {
    Mode_Vertices = 0x01, //!< Spheres around the vertices.
    Mode_Edges    = 0x02, //!< Tubes around the edges.
    Mode_All      = Mode_Vertices | Mode_Edges
  };

public:

  //! Returns the default tolerance threshold for a shape with the given max
  //! tolerance. Meshing all sub-shapes of a healthy model is a waste: the
  //! spheres of `Precision::Confusion()` radius are not visible anyway, while
  //! their triangles are still there to render.
  //! \param[in] maxToler the max tolerance of the shape in question.
  //! \return the tolerance threshold to use.
  asiAlgo_EXPORT static double
    AutoThreshold(const double maxToler);

public:

  //! Ctor.
  //! \param[in] shape    the B-Rep shape to analyze.
  //! \param[in] progress the progress notifier.
  //! \param[in] plotter  the imperative plotter.
  asiAlgo_EXPORT
    asiAlgo_TolerantEnvelope(const TopoDS_Shape&  shape,
                             ActAPI_ProgressEntry progress = nullptr,
                             ActAPI_PlotterEntry  plotter  = nullptr);

public:

  //! Constructs the tolerance envelopes.
  //!
  //! \param[in] mode     the kinds of envelopes to construct (see Mode).
  //! \param[in] tolerMin the sub-shapes whose tolerances do not exceed this
  //!                     value are skipped. Meshing all sub-shapes of a
  //!                     healthy model makes little sense as the spheres of
  //!                     `Precision::Confusion()` radius are not visible
  //!                     anyway. If a negative value is passed, the threshold
  //!                     is derived from the max tolerance of the shape. Pass
  //!                     0 to mesh everything.
  //! \return true in case of success, false -- otherwise.
  asiAlgo_EXPORT bool
    Perform(const int    mode     = Mode_All,
            const double tolerMin = -1.);

public:

  //! Sets the reference size to judge the tolerances against. By default the
  //! bounding box of the analyzed shape is used, which is not what you want
  //! when the shape is a subset of a bigger model, e.g., a handful of loose
  //! vertices: their bounding box says nothing about the size of the part
  //! they came from.
  //! \param[in] diagonal the diagonal of the bounding box of the whole model.
  void SetSizeReference(const double diagonal)
  {
    m_diagonalRef = diagonal;
  }

  //! Enables/disables the exploration of the nested sub-shapes. By default the
  //! shape is explored down to its vertices and edges, which is what you want
  //! for a solid or a shell. Switch the exploration off when the shape is
  //! already a curated collection of sub-shapes, e.g., a compound of the
  //! vertices and edges falling into a single tolerance range: exploring it
  //! would pull in the vertices of those edges as well, and those vertices
  //! belong to the other ranges.
  //! \param[in] on true to explore the nested sub-shapes, false to take the
  //!               direct children of the shape as they are.
  void SetExploreSubShapes(const bool on)
  {
    m_bExplore = on;
  }

  //! Sets the magnification factor for the constructed primitives. The radii
  //! of the spheres and the tubes are multiplied by this factor, which is the
  //! only way to see the tolerances of a reasonably healthy model: at the true
  //! scale they are way below one pixel. Mind that the magnified envelopes are
  //! no longer a literal picture of the tolerance zones: they remain
  //! comparable with each other, but not with the features of the part.
  //!
  //! The selection of the sub-shapes to mesh is not affected: the tolerance
  //! threshold is always checked against the true tolerance values.
  //!
  //! \param[in] scale the magnification factor (1.0 for the true scale).
  void SetScale(const double scale)
  {
    m_scale = (scale > 0.) ? scale : 1.;
  }

  //! Sets the linear deflection to sample the edges with. It is only used as a
  //! fallback: whenever an edge already carries the polygon its visualization
  //! is built from, that very polygon is reused so that a tube follows exactly
  //! the polyline you see in the viewer.
  //! \param[in] defl the deflection to use. A non-positive value asks for the
  //!                 same automatic deflection the faceter would choose.
  void SetDeflection(const double defl)
  {
    m_deflection = defl;
  }

  //! \return the magnification factor.
  double GetScale() const
  {
    return m_scale;
  }

  //! \return shape to analyze.
  const TopoDS_Shape& GetShape() const
  {
    return m_shape;
  }

  //! \return the mesh of the spheres covering the vertices.
  const Handle(Poly_Triangulation)& GetSpheres() const
  {
    return m_spheres;
  }

  //! \return the mesh of the tubes surrounding the edges.
  const Handle(Poly_Triangulation)& GetTubes() const
  {
    return m_tubes;
  }

  //! Returns the spheres and the tubes merged into a single mesh.
  //! \return the merged mesh or null if nothing was constructed.
  asiAlgo_EXPORT Handle(Poly_Triangulation)
    GetEnvelope() const;

  //! \return the number of the meshed vertices.
  int GetNbSpheres() const
  {
    return m_nbSpheres;
  }

  //! \return the number of the meshed edges.
  int GetNbTubes() const
  {
    return m_nbTubes;
  }

  //! \return the effectively used tolerance threshold.
  double GetTolerMin() const
  {
    return m_tolerMin;
  }

  //! \return the max tolerance among the meshed sub-shapes.
  double GetMaxToler() const
  {
    return m_maxToler;
  }

  //! \return the diagonal of the bounding box of the analyzed shape.
  double GetDiagonal() const
  {
    return m_diagonal;
  }

protected:

  //! Returns the polyline to sweep a tube along. The polygon the edge is
  //! visualized with is preferred, so that the tube follows exactly the
  //! polyline seen in the viewer. If the edge carries no polygon (e.g., the
  //! model has never been tessellated), the 3D curve is discretized with the
  //! same deflection the faceter would use.
  //! \param[in]  edge   the edge in question.
  //! \param[out] points the polyline stations.
  //! \return true if a polyline of at least two points was obtained.
  asiAlgo_EXPORT bool
    edgePolyline(const TopoDS_Edge&   edge,
                 std::vector<gp_Pnt>& points) const;

  //! Appends the mesh of a sphere to the passed mesh buffers.
  //! \param[in]     center the center of the sphere.
  //! \param[in]     radius the radius of the sphere.
  //! \param[in,out] nodes  the accumulated nodes.
  //! \param[in,out] tris   the accumulated triangles.
  asiAlgo_EXPORT void
    addSphere(const gp_Pnt&               center,
              const double                radius,
              std::vector<gp_Pnt>&        nodes,
              std::vector<Poly_Triangle>& tris) const;

  //! Appends the mesh of a tube to the passed mesh buffers. The tube is swept
  //! along the passed polyline, with the local frames propagated by parallel
  //! transport to avoid twisting.
  //! \param[in]     points the stations of the guide polyline.
  //! \param[in]     radius the radius of the tube.
  //! \param[in,out] nodes  the accumulated nodes.
  //! \param[in,out] tris   the accumulated triangles.
  asiAlgo_EXPORT void
    addTube(const std::vector<gp_Pnt>&  points,
            const double                radius,
            std::vector<gp_Pnt>&        nodes,
            std::vector<Poly_Triangle>& tris) const;

  //! Chooses the tessellation resolution for a primitive of the given radius.
  //! There is no point in facetting a sphere of 1.e-7 radius as finely as a sphere
  //! comparable in size with the part itself.
  //! \param[in]  radius the radius of the primitive in question.
  //! \param[out] nU     the number of the samples in the circumferential
  //!                    direction.
  //! \param[out] nV     the number of the samples in the meridional direction.
  asiAlgo_EXPORT void
    chooseResolution(const double radius,
                     int&         nU,
                     int&         nV) const;

  //! Converts the accumulated mesh buffers to a triangulation.
  //! \param[in] nodes the accumulated nodes.
  //! \param[in] tris  the accumulated triangles.
  //! \return the constructed triangulation or null if the buffers are empty.
  asiAlgo_EXPORT Handle(Poly_Triangulation)
    toTriangulation(const std::vector<gp_Pnt>&        nodes,
                    const std::vector<Poly_Triangle>& tris) const;

protected:

  TopoDS_Shape               m_shape;        //!< Shape to analyze.
  Handle(Poly_Triangulation) m_spheres;      //!< Spheres covering the vertices.
  Handle(Poly_Triangulation) m_tubes;        //!< Tubes surrounding the edges.
  int                        m_nbSpheres;    //!< Number of the meshed vertices.
  int                        m_nbTubes;      //!< Number of the meshed edges.
  double                     m_tolerMin;     //!< Effective tolerance threshold.
  double                     m_deflection;   //!< Fallback deflection for the edges.
  double                     m_maxToler;     //!< Max tolerance encountered.
  double                     m_diagonal;     //!< Diagonal of the bounding box.
  double                     m_diagonalRef;  //!< Externally imposed reference size.
  bool                       m_bExplore;     //!< Whether to explore nested sub-shapes.
  double                     m_scale;        //!< Magnification factor for the primitives.

};

#endif
