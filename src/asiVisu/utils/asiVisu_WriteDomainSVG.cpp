//-----------------------------------------------------------------------------
// Created on: 23 April 2026
//-----------------------------------------------------------------------------
// Copyright (c) 2026-present, Sergey Slyadnev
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
#include <asiVisu_WriteDomainSVG.h>

// asiVisu includes
#include <asiVisu_PrsManager.h>

// VTK includes
#pragma warning(push, 0)
#include <vtkActor.h>
#include <vtkActorCollection.h>
#include <vtkAxesActor.h>
#include <vtkCellArray.h>
#include <vtkCellData.h>
#include <vtkDataArray.h>
#include <vtkMapper.h>
#include <vtkMath.h>
#include <vtkPointData.h>
#include <vtkPoints.h>
#include <vtkPolyData.h>
#include <vtkPolyDataMapper.h>
#include <vtkPropCollection.h>
#include <vtkProperty.h>
#include <vtkRenderer.h>
#include <vtkScalarsToColors.h>
#pragma warning(pop)

// Standard includes
#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>

//-----------------------------------------------------------------------------

namespace
{
  //! Converts a VTK color channel in [0, 1] to an integer in [0, 255].
  inline int ColorByte(const double channel)
  {
    int v = (int) std::round(channel * 255.0);
    if ( v < 0 )   v = 0;
    if ( v > 255 ) v = 255;
    return v;
  }

  //! Builds an SVG `rgb(r, g, b)` color string from a [0, 1] triple.
  std::string RgbString(const double r, const double g, const double b)
  {
    std::string s = "rgb(";
    s += std::to_string( ColorByte(r) );
    s += ", ";
    s += std::to_string( ColorByte(g) );
    s += ", ";
    s += std::to_string( ColorByte(b) );
    s += ")";
    return s;
  }

  //! Collects the set of raw pointers to all `vtkActor` sub-props owned by
  //! the presentation manager's trihedron (if any). Those actors live inside
  //! the renderer's actor collection but are not part of the scene content
  //! the caller wants in the SVG.
  void CollectTrihedronActors(asiVisu_PrsManager*    prsMgr,
                              std::set<vtkActor*>&   out)
  {
    if ( !prsMgr )
      return;

    vtkAxesActor* trih = prsMgr->GetTrihedron();
    //
    if ( !trih )
      return;

    vtkSmartPointer<vtkPropCollection> props = vtkSmartPointer<vtkPropCollection>::New();
    trih->GetActors(props);
    //
    props->InitTraversal();
    while ( vtkProp* p = props->GetNextProp() )
    {
      if ( vtkActor* a = vtkActor::SafeDownCast(p) )
        out.insert(a);
    }
  }
}

//-----------------------------------------------------------------------------

void asiVisu_WriteDomainSVG::t_cellColoring::GetColor(const int localCellIdx,
                                                      double    rgb[3]) const
{
  if ( scalars && lut )
  {
    const int globalIdx = cellOffset + localCellIdx;
    //
    if ( globalIdx >= 0 && globalIdx < (int) scalars->GetNumberOfTuples() )
    {
      const double val = scalars->GetComponent(globalIdx, 0);
      lut->GetColor(val, rgb);
      return;
    }
  }
  rgb[0] = fallback[0];
  rgb[1] = fallback[1];
  rgb[2] = fallback[2];
}

//-----------------------------------------------------------------------------

asiVisu_WriteDomainSVG::asiVisu_WriteDomainSVG(const vtkSmartPointer<asiVisu_PrsManager>& prsMgr,
                                               ActAPI_ProgressEntry                       progress,
                                               ActAPI_PlotterEntry                        plotter)
//
: ActAPI_IAlgorithm   (progress, plotter),
  m_prsMgr            (prsMgr),
  m_bIncludeInvisible (false)
{}

//-----------------------------------------------------------------------------

bool asiVisu_WriteDomainSVG::Perform(const t_asciiString&  path,
                                     const t_drawingStyle& style)
{
  if ( !m_prsMgr )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "Presentation manager is null.");
    return false;
  }

  vtkRenderer* renderer = m_prsMgr->GetRenderer();
  //
  if ( !renderer )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "Renderer is null.");
    return false;
  }

  // Build the trihedron skip set once per run.
  m_skipActors.clear();
  ::CollectTrihedronActors(m_prsMgr, m_skipActors);

  // Compute XY bounds of the scene, ignoring trihedron sub-actors.
  double xMin = 0., xMax = 0., yMin = 0., yMax = 0.;
  //
  if ( !this->computeBounds(xMin, xMax, yMin, yMax) )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "Scene is empty: nothing to export.");
    return false;
  }

  // Uniform scaling so that the largest XY extent matches the requested
  // canvas max dimension. Same logic as `asiAlgo_WriteSVG::Write()`.
  double scaleCoeff = 1.;
  //
  if ( style.CanvasMaxDim.has_value() )
  {
    const double dx = std::fabs(xMax - xMin);
    const double dy = std::fabs(yMax - yMin);
    //
    if ( dx > dy )
      scaleCoeff = *style.CanvasMaxDim / dx;
    else
      scaleCoeff = *style.CanvasMaxDim / dy;
  }
  //
  xMin *= scaleCoeff;
  xMax *= scaleCoeff;
  yMin *= scaleCoeff;
  yMax *= scaleCoeff;

  const double width        = std::fabs(xMax - xMin);
  const double height       = std::fabs(yMax - yMin);
  const double maxDim       = std::max(width, height);
  const double pad          = maxDim * style.CanvasPadding * style.PaddingScaleCoeff;
  const int    canvasWidth  = (int) std::round(width  + pad * 2);
  const int    canvasHeight = (int) std::round(height + pad * 2);

  // Conversion factor from VTK's pixel units (used by `vtkProperty` for line
  // width and point size) to the viewBox's world units. Without this, a
  // line width of 2px emitted as `stroke-width="2"` swallows the drawing
  // when the viewBox spans only a handful of world units.
  const int    maxCanvasPx    = std::max(canvasWidth, canvasHeight);
  const double worldsPerPixel = (maxCanvasPx > 0) ? (maxDim / maxCanvasPx) : 1.0;
  const double pxScale        = worldsPerPixel * style.LineWidthScaleCoeff;

  // Serialize actors into a string buffer.
  std::stringstream body;
  //
  vtkActorCollection* actors = renderer->GetActors();
  actors->InitTraversal();
  //
  int actorIndex = 0;
  while ( vtkActor* actor = actors->GetNextActor() )
  {
    if ( !m_bIncludeInvisible && !actor->GetVisibility() )
      continue;
    //
    if ( m_skipActors.count(actor) )
      continue;

    this->writeActor(actor, scaleCoeff, pxScale, actorIndex++, body);
  }

  // Open the file once the body is ready.
  std::ofstream file;
  file.open( path.ToCString(), std::ios::out | std::ios::trunc );
  //
  if ( !file.is_open() )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "Cannot open file for SVG export: '%1'." << path);
    return false;
  }

  // Write the SVG envelope. Y axis is flipped (SVG Y grows downward), so we
  // translate the viewBox by -yMax and emit each point with a negated Y.
  file << "<svg width=\""   << width
       << "\" height=\""    << height
       << "\" saveAspectRatio=\"xMinYMin meet\""
       << " viewBox=\""     << (xMin - pad) << " "
                            << (-yMax - pad) << " "
                            << canvasWidth   << " "
                            << canvasHeight
       << "\" xmlns=\"http://www.w3.org/2000/svg\" version=\"1.1\">\n\n"
       << body.rdbuf()
       << "\n</svg>\n";

  return true;
}

//-----------------------------------------------------------------------------

bool asiVisu_WriteDomainSVG::computeBounds(double& xMin, double& xMax,
                                           double& yMin, double& yMax)
{
  xMin = +VTK_DOUBLE_MAX;  yMin = +VTK_DOUBLE_MAX;
  xMax = -VTK_DOUBLE_MAX;  yMax = -VTK_DOUBLE_MAX;

  vtkRenderer*        renderer = m_prsMgr->GetRenderer();
  vtkActorCollection* actors   = renderer->GetActors();
  //
  actors->InitTraversal();

  bool any = false;
  //
  while ( vtkActor* actor = actors->GetNextActor() )
  {
    if ( !m_bIncludeInvisible && !actor->GetVisibility() )
      continue;
    //
    if ( m_skipActors.count(actor) )
      continue;
    //
    if ( !actor->GetMapper() )
      continue;

    // Actor bounds are in world coords and already include the actor's
    // transform - exactly what we want to see in the drawing.
    double bnds[6];
    actor->GetBounds(bnds);
    //
    if ( !vtkMath::AreBoundsInitialized(bnds) )
      continue;

    if ( bnds[0] < xMin ) xMin = bnds[0];
    if ( bnds[1] > xMax ) xMax = bnds[1];
    if ( bnds[2] < yMin ) yMin = bnds[2];
    if ( bnds[3] > yMax ) yMax = bnds[3];
    any = true;
  }

  return any;
}

//-----------------------------------------------------------------------------

void asiVisu_WriteDomainSVG::writeActor(vtkActor*          actor,
                                        const double       scaleCoeff,
                                        const double       pxScale,
                                        const int          actorIndex,
                                        std::stringstream& out)
{
  vtkMapper*   mapper = actor->GetMapper();
  vtkPolyData* pd     = mapper ? vtkPolyData::SafeDownCast( mapper->GetInput() ) : nullptr;
  //
  if ( !pd )
    return;

  vtkProperty* prop = actor->GetProperty();
  //
  double rgb[3] = { 0., 0., 0. };
  double lineWidth = 1.;
  double pointSize = 1.;
  //
  if ( prop )
  {
    prop->GetColor(rgb);
    lineWidth = prop->GetLineWidth();
    pointSize = prop->GetPointSize();
  }

  // If the mapper uses scalar visibility, resolve per-cell colors via the
  // mapper's lookup table. The Domain pipeline does this via the cell-data
  // array named `ARRNAME_ORIENT_SCALARS`, which encodes edge orientation;
  // without this, every curve comes out in the actor's default flat color
  // (often white, which is invisible on a white SVG background).
  vtkPolyDataMapper* pdMapper = vtkPolyDataMapper::SafeDownCast(mapper);
  //
  vtkDataArray*       cellScalars = nullptr;
  vtkScalarsToColors* lut         = nullptr;
  //
  if ( pdMapper && pdMapper->GetScalarVisibility() )
  {
    const int mode = pdMapper->GetScalarMode();
    //
    const bool useCellData =
      (mode == VTK_SCALAR_MODE_USE_CELL_DATA) ||
      (mode == VTK_SCALAR_MODE_USE_CELL_FIELD_DATA);

    if ( useCellData && pd->GetCellData() )
    {
      const char* arrName = pdMapper->GetArrayName();
      //
      cellScalars = ( arrName && arrName[0] )
                      ? pd->GetCellData()->GetArray(arrName)
                      : pd->GetCellData()->GetScalars();
    }
    lut = pdMapper->GetLookupTable();
  }

  // VTK orders cells globally as Verts, Lines, Polys, Strips. The scalar
  // array's row i corresponds to the i-th cell in that global ordering.
  const vtkIdType numVerts = pd->GetNumberOfVerts();
  const vtkIdType numLines = pd->GetNumberOfLines();

  out << "<g id=\"actor_" << actorIndex << "\">\n";
  //
  {
    t_cellColoring coloring;
    coloring.scalars     = cellScalars;
    coloring.lut         = lut;
    coloring.fallback[0] = rgb[0];
    coloring.fallback[1] = rgb[1];
    coloring.fallback[2] = rgb[2];

    // Verts: cell offset = 0.
    coloring.cellOffset = 0;
    this->writeVerts(pd, coloring, pointSize, scaleCoeff, pxScale, out);

    // Lines: cell offset = numVerts.
    coloring.cellOffset = (int) numVerts;
    this->writePolyLines(pd, coloring, lineWidth, scaleCoeff, pxScale, out);

    // Polys: cell offset = numVerts + numLines.
    coloring.cellOffset = (int) (numVerts + numLines);
    this->writePolygons(pd, coloring, scaleCoeff, pxScale, out);
  }
  out << "</g>\n";
}

//-----------------------------------------------------------------------------

void asiVisu_WriteDomainSVG::writePolyLines(vtkPolyData*          pd,
                                            const t_cellColoring& coloring,
                                            const double          lineWidth,
                                            const double          scaleCoeff,
                                            const double          pxScale,
                                            std::stringstream&    out)
{
  vtkCellArray* lines = pd->GetLines();
  vtkPoints*    pts   = pd->GetPoints();
  //
  if ( !lines || !pts || lines->GetNumberOfCells() == 0 )
    return;

  // VTK's line width is in pixels; convert to viewBox units so strokes stay
  // visually consistent regardless of the drawing's world-space extent.
  const double svgStrokeWidth = lineWidth * pxScale;

  // Flat-colored group when there are no per-cell scalars, else we emit
  // per-polyline stroke attributes inside a neutral group.
  const bool flat = !coloring.HasScalars();
  //
  if ( flat )
  {
    const std::string color = ::RgbString(coloring.fallback[0],
                                          coloring.fallback[1],
                                          coloring.fallback[2]);
    out << "  <g fill=\"none\" stroke=\"" << color << "\""
           " stroke-linecap=\"round\" stroke-linejoin=\"round\""
           " stroke-width=\"" << svgStrokeWidth << "\">\n";
  }
  else
  {
    out << "  <g fill=\"none\""
           " stroke-linecap=\"round\" stroke-linejoin=\"round\""
           " stroke-width=\"" << svgStrokeWidth << "\">\n";
  }

  vtkIdType  npts  = 0;
  const vtkIdType* ptIds = nullptr;
  //
  lines->InitTraversal();
  vtkIdType localIdx = 0;
  while ( lines->GetNextCell(npts, ptIds) )
  {
    if ( npts < 2 )
    {
      ++localIdx;
      continue;
    }

    if ( flat )
    {
      out << "    <polyline points=\"";
    }
    else
    {
      double rgb[3];
      coloring.GetColor((int) localIdx, rgb);
      out << "    <polyline stroke=\""
          << ::RgbString(rgb[0], rgb[1], rgb[2]) << "\" points=\"";
    }

    for ( vtkIdType i = 0; i < npts; ++i )
    {
      double p[3];
      pts->GetPoint(ptIds[i], p);
      //
      if ( i ) out << " ";
      out << (p[0] * scaleCoeff) << "," << (-p[1] * scaleCoeff);
    }
    out << "\" />\n";
    //
    ++localIdx;
  }
  out << "  </g>\n";
}

//-----------------------------------------------------------------------------

void asiVisu_WriteDomainSVG::writeVerts(vtkPolyData*          pd,
                                        const t_cellColoring& coloring,
                                        const double          pointSize,
                                        const double          scaleCoeff,
                                        const double          pxScale,
                                        std::stringstream&    out)
{
  vtkCellArray* verts = pd->GetVerts();
  vtkPoints*    pts   = pd->GetPoints();
  //
  if ( !verts || !pts || verts->GetNumberOfCells() == 0 )
    return;

  // VTK point size is a diameter in screen pixels; convert to viewBox units
  // so circles are dots in the drawing, not blobs the size of the canvas.
  const double radius = 0.5 * pointSize * pxScale;

  const bool flat = !coloring.HasScalars();
  //
  if ( flat )
  {
    const std::string color = ::RgbString(coloring.fallback[0],
                                          coloring.fallback[1],
                                          coloring.fallback[2]);
    out << "  <g fill=\"" << color << "\" stroke=\"none\">\n";
  }
  else
  {
    out << "  <g stroke=\"none\">\n";
  }

  vtkIdType  npts  = 0;
  const vtkIdType* ptIds = nullptr;
  //
  verts->InitTraversal();
  vtkIdType localIdx = 0;
  while ( verts->GetNextCell(npts, ptIds) )
  {
    std::string cellColor;
    if ( !flat )
    {
      double rgb[3];
      coloring.GetColor((int) localIdx, rgb);
      cellColor = ::RgbString(rgb[0], rgb[1], rgb[2]);
    }

    for ( vtkIdType i = 0; i < npts; ++i )
    {
      double p[3];
      pts->GetPoint(ptIds[i], p);
      //
      if ( flat )
      {
        out << "    <circle cx=\"" << (p[0] * scaleCoeff)
            << "\" cy=\""          << (-p[1] * scaleCoeff)
            << "\" r=\""           << radius
            << "\" />\n";
      }
      else
      {
        out << "    <circle fill=\"" << cellColor << "\" cx=\"" << (p[0] * scaleCoeff)
            << "\" cy=\""            << (-p[1] * scaleCoeff)
            << "\" r=\""             << radius
            << "\" />\n";
      }
    }
    //
    ++localIdx;
  }
  out << "  </g>\n";
}

//-----------------------------------------------------------------------------

void asiVisu_WriteDomainSVG::writePolygons(vtkPolyData*          pd,
                                           const t_cellColoring& coloring,
                                           const double          scaleCoeff,
                                           const double          /*pxScale*/,
                                           std::stringstream&    out)
{
  vtkCellArray* polys = pd->GetPolys();
  vtkPoints*    pts   = pd->GetPoints();
  //
  if ( !polys || !pts || polys->GetNumberOfCells() == 0 )
    return;

  const bool flat = !coloring.HasScalars();
  //
  if ( flat )
  {
    const std::string color = ::RgbString(coloring.fallback[0],
                                          coloring.fallback[1],
                                          coloring.fallback[2]);
    out << "  <g fill=\"" << color << "\" stroke=\"none\">\n";
  }
  else
  {
    out << "  <g stroke=\"none\">\n";
  }

  vtkIdType  npts  = 0;
  const vtkIdType* ptIds = nullptr;
  //
  polys->InitTraversal();
  vtkIdType localIdx = 0;
  while ( polys->GetNextCell(npts, ptIds) )
  {
    if ( npts < 3 )
    {
      ++localIdx;
      continue;
    }

    if ( flat )
    {
      out << "    <polygon points=\"";
    }
    else
    {
      double rgb[3];
      coloring.GetColor((int) localIdx, rgb);
      out << "    <polygon fill=\""
          << ::RgbString(rgb[0], rgb[1], rgb[2]) << "\" points=\"";
    }

    for ( vtkIdType i = 0; i < npts; ++i )
    {
      double p[3];
      pts->GetPoint(ptIds[i], p);
      //
      if ( i ) out << " ";
      out << (p[0] * scaleCoeff) << "," << (-p[1] * scaleCoeff);
    }
    out << "\" />\n";
    //
    ++localIdx;
  }
  out << "  </g>\n";
}
