//-----------------------------------------------------------------------------
// Created on: 13 March 2026
//-----------------------------------------------------------------------------
// Copyright (c) 2015-present, Sergey Slyadnev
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
#include <asiVisu_Legend.h>

// VTK includes
#pragma warning(push, 0)
#include <vtkCellArray.h>
#include <vtkCellData.h>
#include <vtkCoordinate.h>
#include <vtkPoints.h>
#include <vtkPolyData.h>
#include <vtkPolyDataMapper2D.h>
#include <vtkRenderer.h>
#include <vtkRenderWindow.h>
#include <vtkTextProperty.h>
#include <vtkUnsignedCharArray.h>
#pragma warning(pop)

#include <algorithm>

//-----------------------------------------------------------------------------

asiVisu_Legend::asiVisu_Legend()
  : m_iBaseFontSize    (16),
    m_iPosX            (10),
    m_iPosY            (10),
    m_bIsRendered      (false),
    m_pRenderer        (nullptr),
    m_pInteractor      (nullptr),
    m_tagPress         (0),
    m_tagMove          (0),
    m_tagRelease       (0),
    m_bDragging        (false),
    m_iDragStartMouseX (0),
    m_iDragStartMouseY (0),
    m_iBBoxX0(0), m_iBBoxY0(0), m_iBBoxX1(0), m_iBBoxY1(0),
    m_iOrigBBoxX0(0), m_iOrigBBoxY0(0), m_iOrigBBoxX1(0), m_iOrigBBoxY1(0)
{
}

//-----------------------------------------------------------------------------

asiVisu_Legend::~asiVisu_Legend()
{
  DisableDrag();
  // No RemoveFromRenderer() here: when PrsManager owns this legend,
  // it calls RemoveFromRenderer() before deleting.
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::AddItem(const double r,
                             const double g,
                             const double b,
                             const char*  label)
{
  m_items.push_back( {r, g, b, std::string(label)} );
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::ClearItems()
{
  m_items.clear();
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::SetBaseFontSize(const int fontSize)
{
  m_iBaseFontSize = fontSize;
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::SetPosition(const int x, const int y)
{
  m_iPosX = x;
  m_iPosY = y;
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::AddToRenderer(vtkRenderer* renderer)
{
  if ( !renderer )
    return;

  RemoveFromRenderer();

  buildActors(renderer);

  for ( auto& actor : m_allActors )
    renderer->AddActor(actor);

  m_pRenderer   = renderer;
  m_bIsRendered = true;

  // Force a render so the legend appears immediately,
  // without waiting for a mouse-over event.
  if ( renderer->GetRenderWindow() )
    renderer->GetRenderWindow()->Render();
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::RemoveFromRenderer()
{
  if ( !m_bIsRendered || !m_pRenderer )
    return;

  for ( auto& actor : m_allActors )
    m_pRenderer->RemoveActor(actor);

  clearActors();
  m_pRenderer   = nullptr;
  m_bIsRendered = false;
}

//-----------------------------------------------------------------------------

const std::vector<vtkSmartPointer<vtkActor2D>>&
  asiVisu_Legend::GetActors() const
{
  return m_allActors;
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::buildActors(vtkRenderer* renderer)
{
  clearActors();

  if ( m_items.empty() )
    return;

  /* ============================================
   *  Compute DPI scale factor from window size.
   * ============================================ */

  double dpiScale = 1.0;

  if ( renderer->GetRenderWindow() )
  {
    int* winSize = renderer->GetRenderWindow()->GetSize();

    if ( winSize[1] > 0 )
      dpiScale = winSize[1] / 1080.0; // 1080p is the reference.
  }

  // Clamp so the legend is never absurdly small or large.
  dpiScale = std::max(0.8, std::min(dpiScale, 4.0));

  const int fontSize  = (int)(m_iBaseFontSize * dpiScale);
  const int rectSize  = fontSize;
  const int rowHeight = fontSize + (int)(6 * dpiScale);
  const int gap       = (int)(6 * dpiScale);
  const int posX      = (int)(m_iPosX * dpiScale);
  const int posY      = (int)(m_iPosY * dpiScale);
  const int n         = (int) m_items.size();

  /* ============================================
   *  Build colored rectangles as a single mesh.
   * ============================================ */

  vtkSmartPointer<vtkPoints>
    pts = vtkSmartPointer<vtkPoints>::New();

  vtkSmartPointer<vtkCellArray>
    quads = vtkSmartPointer<vtkCellArray>::New();

  vtkSmartPointer<vtkUnsignedCharArray>
    colors = vtkSmartPointer<vtkUnsignedCharArray>::New();
  //
  colors->SetNumberOfComponents(3);
  colors->SetName("Colors");

  for ( int i = 0; i < n; ++i )
  {
    const double y = posY + i * rowHeight;
    const double x = posX;

    const vtkIdType base = pts->GetNumberOfPoints();
    pts->InsertNextPoint(x,            y,            0);
    pts->InsertNextPoint(x + rectSize, y,            0);
    pts->InsertNextPoint(x + rectSize, y + rectSize, 0);
    pts->InsertNextPoint(x,            y + rectSize, 0);

    vtkIdType quad[4] = {base, base + 1, base + 2, base + 3};
    quads->InsertNextCell(4, quad);

    unsigned char rgb[3] = { static_cast<unsigned char>(m_items[i].R * 255),
                             static_cast<unsigned char>(m_items[i].G * 255),
                             static_cast<unsigned char>(m_items[i].B * 255) };
    colors->InsertNextTypedTuple(rgb);
  }

  vtkSmartPointer<vtkPolyData>
    polyData = vtkSmartPointer<vtkPolyData>::New();
  //
  polyData->SetPoints(pts);
  polyData->SetPolys(quads);
  polyData->GetCellData()->SetScalars(colors);

  vtkSmartPointer<vtkCoordinate>
    coord = vtkSmartPointer<vtkCoordinate>::New();
  //
  coord->SetCoordinateSystemToDisplay();

  vtkSmartPointer<vtkPolyDataMapper2D>
    mapper = vtkSmartPointer<vtkPolyDataMapper2D>::New();
  //
  mapper->SetInputData(polyData);
  mapper->SetTransformCoordinate(coord);

  m_rectActor = vtkSmartPointer<vtkActor2D>::New();
  m_rectActor->SetMapper(mapper);
  m_allActors.push_back(m_rectActor);

  /* =====================
   *  Build text actors.
   * ===================== */

  for ( int i = 0; i < n; ++i )
  {
    const int y = posY + i * rowHeight;
    const int x = posX + rectSize + gap;

    vtkSmartPointer<vtkTextActor>
      ta = vtkSmartPointer<vtkTextActor>::New();
    //
    ta->SetInput( m_items[i].Label.c_str() );
    ta->SetPosition(x, y);
    ta->GetTextProperty()->SetFontSize(fontSize);
    ta->GetTextProperty()->SetColor(m_items[i].R, m_items[i].G, m_items[i].B);

    m_textActors.push_back(ta);
    m_allActors.push_back(ta);
  }

  /* ==================================================
   *  Compute bounding box for drag hit testing.
   * ================================================== */

  {
    int maxLabelLen = 0;
    for ( const auto& item : m_items )
      maxLabelLen = std::max( maxLabelLen, (int) item.Label.size() );

    const int padding     = (int)(8 * dpiScale);
    const int approxTextW = (int)(maxLabelLen * fontSize * 0.7);

    m_iBBoxX0 = posX - padding;
    m_iBBoxY0 = posY - padding;
    m_iBBoxX1 = posX + rectSize + gap + approxTextW + padding;
    m_iBBoxY1 = posY + (n - 1) * rowHeight + rectSize + padding;
  }
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::clearActors()
{
  m_rectActor = nullptr;
  m_textActors.clear();
  m_allActors.clear();
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::EnableDrag(vtkRenderWindowInteractor* interactor)
{
  DisableDrag();

  if ( !interactor )
    return;

  m_pInteractor  = interactor;
  m_dragCallback = vtkSmartPointer<vtkCallbackCommand>::New();
  m_dragCallback->SetClientData(this);
  m_dragCallback->SetCallback(ProcessEvents);

  // Higher priority than the default interactor style (0.0) so
  // the legend gets first crack at mouse events.
  const float priority = 10.0f;

  m_tagPress   = interactor->AddObserver(
                    vtkCommand::LeftButtonPressEvent,   m_dragCallback, priority);
  m_tagMove    = interactor->AddObserver(
                    vtkCommand::MouseMoveEvent,         m_dragCallback, priority);
  m_tagRelease = interactor->AddObserver(
                    vtkCommand::LeftButtonReleaseEvent,  m_dragCallback, priority);
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::DisableDrag()
{
  if ( m_pInteractor )
  {
    if ( m_tagPress )
      m_pInteractor->RemoveObserver(m_tagPress);
    if ( m_tagMove )
      m_pInteractor->RemoveObserver(m_tagMove);
    if ( m_tagRelease )
      m_pInteractor->RemoveObserver(m_tagRelease);
  }

  m_dragCallback = nullptr;
  m_pInteractor  = nullptr;
  m_tagPress     = 0;
  m_tagMove      = 0;
  m_tagRelease   = 0;
  m_bDragging    = false;
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::ProcessEvents(vtkObject*    caller,
                                   unsigned long eventId,
                                   void*         clientData,
                                   void*         /*callData*/)
{
  auto* self       = static_cast<asiVisu_Legend*>(clientData);
  auto* interactor = static_cast<vtkRenderWindowInteractor*>(caller);
  int*  pos        = interactor->GetEventPosition();

  switch ( eventId )
  {
    case vtkCommand::LeftButtonPressEvent:
      self->onPress(pos[0], pos[1]);
      break;
    case vtkCommand::MouseMoveEvent:
      self->onMove(pos[0], pos[1]);
      break;
    case vtkCommand::LeftButtonReleaseEvent:
      self->onRelease();
      break;
  }
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::onPress(int x, int y)
{
  if ( !hitTest(x, y) )
    return;

  m_bDragging        = true;
  m_iDragStartMouseX = x;
  m_iDragStartMouseY = y;
  capturePositions();

  // Consume the event so the interactor style doesn't start rotation.
  m_dragCallback->AbortFlagOn();
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::onMove(int x, int y)
{
  if ( !m_bDragging )
    return;

  const int dx = x - m_iDragStartMouseX;
  const int dy = y - m_iDragStartMouseY;

  // Shift text actors.
  for ( size_t i = 0; i < m_textActors.size(); ++i )
  {
    m_textActors[i]->SetPosition(
      m_origTextPositions[i].first  + dx,
      m_origTextPositions[i].second + dy );
  }

  // Shift rect mesh points.
  if ( m_rectActor )
  {
    auto* mapper = vtkPolyDataMapper2D::SafeDownCast( m_rectActor->GetMapper() );

    if ( mapper && mapper->GetInput() )
    {
      vtkPoints* pts = mapper->GetInput()->GetPoints();

      for ( vtkIdType j = 0; j < pts->GetNumberOfPoints(); ++j )
      {
        pts->SetPoint(j,
          m_origMeshPoints[j*3 + 0] + dx,
          m_origMeshPoints[j*3 + 1] + dy,
          m_origMeshPoints[j*3 + 2]);
      }
      pts->Modified();
      mapper->GetInput()->Modified();
    }
  }

  // Update bounding box.
  m_iBBoxX0 = m_iOrigBBoxX0 + dx;
  m_iBBoxY0 = m_iOrigBBoxY0 + dy;
  m_iBBoxX1 = m_iOrigBBoxX1 + dx;
  m_iBBoxY1 = m_iOrigBBoxY1 + dy;

  // Re-render.
  if ( m_pRenderer && m_pRenderer->GetRenderWindow() )
    m_pRenderer->GetRenderWindow()->Render();

  // Consume the event.
  m_dragCallback->AbortFlagOn();
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::onRelease()
{
  if ( !m_bDragging )
    return;

  m_bDragging = false;

  // Consume the event to prevent a spurious pick.
  m_dragCallback->AbortFlagOn();
}

//-----------------------------------------------------------------------------

bool asiVisu_Legend::hitTest(int x, int y) const
{
  return ( x >= m_iBBoxX0 && x <= m_iBBoxX1 &&
           y >= m_iBBoxY0 && y <= m_iBBoxY1 );
}

//-----------------------------------------------------------------------------

void asiVisu_Legend::capturePositions()
{
  // Capture text actor positions.
  m_origTextPositions.clear();
  for ( const auto& ta : m_textActors )
  {
    double* dpos = ta->GetPosition();
    m_origTextPositions.push_back( { dpos[0], dpos[1] } );
  }

  // Capture mesh points.
  m_origMeshPoints.clear();
  if ( m_rectActor )
  {
    auto* mapper = vtkPolyDataMapper2D::SafeDownCast( m_rectActor->GetMapper() );

    if ( mapper && mapper->GetInput() )
    {
      vtkPoints* pts  = mapper->GetInput()->GetPoints();
      const vtkIdType nPts = pts->GetNumberOfPoints();

      m_origMeshPoints.resize(nPts * 3);
      for ( vtkIdType j = 0; j < nPts; ++j )
      {
        double p[3];
        pts->GetPoint(j, p);
        m_origMeshPoints[j*3 + 0] = p[0];
        m_origMeshPoints[j*3 + 1] = p[1];
        m_origMeshPoints[j*3 + 2] = p[2];
      }
    }
  }

  // Capture bounding box.
  m_iOrigBBoxX0 = m_iBBoxX0;
  m_iOrigBBoxY0 = m_iBBoxY0;
  m_iOrigBBoxX1 = m_iBBoxX1;
  m_iOrigBBoxY1 = m_iBBoxY1;
}
