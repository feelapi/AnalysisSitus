//-----------------------------------------------------------------------------
// Created on: 30 July 2026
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
#include <asiUI_ViewerAsm.h>

// asiUI includes
#include <asiUI_ViewerAsmWindow.h>

// OCCT includes
#include <AIS_SelectionScheme.hxx>
#include <Aspect_DisplayConnection.hxx>
#include <OpenGl_GraphicDriver.hxx>
#include <Prs3d_Drawer.hxx>
#include <Prs3d_LineAspect.hxx>
#include <Prs3d_PointAspect.hxx>
#include <Prs3d_ShadingAspect.hxx>
#include <Quantity_Color.hxx>

// Qt includes
#pragma warning(push, 0)
#include <QApplication>
#include <QContextMenuEvent>
#include <QMouseEvent>
#include <QShowEvent>
#include <QTimer>
#include <QWheelEvent>
#pragma warning(pop)

//-----------------------------------------------------------------------------

namespace
{
  //! Below this many device pixels a press-release pair counts as a click,
  //! not a drag.
  static const int ClickThresholdPx = 3;

  //! How long the scene build waits after the widget has been shown.
  //!
  //! A zero-length timer would not do: on Windows `WM_PAINT` is delivered only
  //! once the message queue has nothing else in it, so a zero timer fires
  //! *before* the window has been painted for the first time, and the build
  //! then blocks the event loop with the surrounding widgets -- tree, toolbar
  //! -- still blank. A short wait lets the first paint through, so what freezes
  //! for the duration of the build is a fully drawn window.
  static const int ScenePaintDelayMs = 50;

  //! Recolors an existing highlight style.
  //!
  //! The style cannot simply be replaced: `AIS_InteractiveContext` builds its
  //! styles linked to the default drawer and with their own aspects already
  //! set up, so the color is pushed into those aspects instead. Setting it
  //! only on the drawer would leave the shading aspect at its original tint.
  void SetHighlightColor(const Handle(Prs3d_Drawer)& style,
                         const Quantity_Color&       color)
  {
    if ( style.IsNull() )
      return;

    style->SetColor(color);

    if ( !style->ShadingAspect().IsNull() )
      style->ShadingAspect()->SetColor(color);
    //
    if ( !style->LineAspect().IsNull() )
      style->LineAspect()->SetColor(color);
    //
    if ( !style->WireAspect().IsNull() )
      style->WireAspect()->SetColor(color);
    //
    if ( !style->FreeBoundaryAspect().IsNull() )
      style->FreeBoundaryAspect()->SetColor(color);
    //
    if ( !style->UnFreeBoundaryAspect().IsNull() )
      style->UnFreeBoundaryAspect()->SetColor(color);
    //
    if ( !style->PointAspect().IsNull() )
      style->PointAspect()->SetColor(color);
  }
}

//-----------------------------------------------------------------------------

asiUI_ViewerAsm::asiUI_ViewerAsm(const Handle(asiAsm::xde::Doc)& doc,
                                 ActAPI_ProgressEntry            progress,
                                 QWidget*                        parent)
: QWidget       (parent),
  m_doc         (doc),
  m_bPopulated  (false),
  m_bFitPending (false),
  m_progress    (progress)
{
  // OpenGL renders straight into this widget's native window, so Qt must not
  // touch the surface itself.
  this->setAttribute(Qt::WA_PaintOnScreen);
  this->setAttribute(Qt::WA_NoSystemBackground);
  this->setAttribute(Qt::WA_NativeWindow);
  //
  this->setBackgroundRole(QPalette::NoRole);
  this->setFocusPolicy(Qt::StrongFocus);
  this->setMouseTracking(true); // For dynamic highlighting.
}

//-----------------------------------------------------------------------------

asiUI_ViewerAsm::~asiUI_ViewerAsm()
{
  if ( !m_scene.IsNull() )
    m_scene->Clear(false);

  if ( !m_view.IsNull() )
    m_view->Remove();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsm::initViewer()
{
  if ( !m_view.IsNull() )
    return; // Already initialized.

  Handle(Aspect_DisplayConnection) displayConnection = new Aspect_DisplayConnection();
  Handle(OpenGl_GraphicDriver)     driver            = new OpenGl_GraphicDriver(displayConnection);

  m_viewer = new V3d_Viewer(driver);
  //
  m_viewer->SetDefaultLights();
  m_viewer->SetLightOn();
  m_viewer->SetDefaultBackgroundColor(Quantity_NOC_BLACK);

  m_ctx = new AIS_InteractiveContext(m_viewer);
  m_ctx->SetDisplayMode(AIS_Shaded, false);
  m_ctx->SetAutomaticHilight(true);

  // Accent the selection. OCCT's stock selected style is GRAY80, which is
  // almost invisible against a shaded assembly; gold matches the bounding box
  // drawn around the selection, so the two read as one signal. The display
  // mode is forced to shaded, otherwise the highlight is drawn as wireframe
  // over a shaded body and reads as noise rather than as a selection.
  ::SetHighlightColor( m_ctx->SelectionStyle(), Quantity_NOC_GOLD );
  m_ctx->SelectionStyle()->SetDisplayMode(AIS_Shaded);

  // Hover stays cyan, i.e. clearly a different signal from "selected".
  ::SetHighlightColor( m_ctx->HighlightStyle(), Quantity_NOC_CYAN1 );
  m_ctx->HighlightStyle()->SetDisplayMode(AIS_Shaded);

  m_view = m_viewer->CreateView();

  // The window reads its geometry from this widget. That keeps the viewport in
  // device pixels without the platform types, and gives the view a device pixel
  // ratio to convert mouse coordinates with -- which Qt 6 needs, since it
  // scales unconditionally.
  Handle(asiUI_ViewerAsmWindow)
    window = new asiUI_ViewerAsmWindow(this, displayConnection);

  m_view->SetWindow(window);
  //
  if ( !window->IsMapped() )
    window->Map();

  // SetDefaultBackgroundColor() only applies to views created after it, so the
  // colour is stated on the view as well to keep the two from drifting apart.
  m_view->SetBackgroundColor(Quantity_NOC_BLACK);

  m_view->SetProj(V3d_XposYnegZpos);
  m_view->TriedronDisplay(Aspect_TOTP_LEFT_LOWER, Quantity_NOC_WHITE, 0.08);
  m_view->MustBeResized();

  // The scene is created empty here. Building it is deferred to Populate(),
  // which the show event schedules onto the event loop: the build is the long
  // operation, and reporting progress from within a paint event would leave
  // the progress indicator unable to repaint itself.
  m_scene = new asiVisuAsm_Scene(m_doc, m_ctx, m_progress);
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsm::Populate(const bool fitCamera)
{
  this->initViewer();

  if ( m_scene.IsNull() )
    return;

  if ( !m_view.IsNull() )
    m_view->MustBeResized();

  m_scene->Build(false);

  // The camera is not fitted here. Fitting needs the final viewport size, and
  // the only moment at which that is guaranteed is a paint event: the native
  // window can still be carrying a provisional size at build time, and fitting
  // against it leaves the model correctly built but entirely outside the
  // frustum -- a black viewport with a perfectly good trihedron in it.
  if ( fitCamera )
    m_bFitPending = true;
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsm::showEvent(QShowEvent* evt)
{
  QWidget::showEvent(evt);

  if ( m_bPopulated )
    return;

  m_bPopulated = true;

  // The viewer is created and the (still empty) scene is painted right here,
  // synchronously. OpenGL owns this native window and Qt never erases it, so
  // until the first Redraw the window shows whatever the desktop compositor
  // left in it -- typically white. Since the scene build that follows blocks
  // the event loop, that stale content would stay on screen for the whole
  // build and read as a hung application. One black frame with the trihedron
  // in it turns the same wait into a viewer that is visibly busy.
  this->initViewer();
  //
  if ( !m_view.IsNull() )
    m_view->Redraw();

  // The build is deferred back to the event loop rather than run here. A show
  // event is delivered before the widget has been laid out, so at
  // this point the geometry is still provisional; letting the event loop
  // settle first is what makes the subsequent camera fit meaningful. It also
  // keeps the (potentially long) build out of the paint path, so the progress
  // indicator remains able to repaint itself.
  QTimer::singleShot( ScenePaintDelayMs, this, SLOT( onPopulate() ) );
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsm::onPopulate()
{
  // Tessellating the prototypes blocks the event loop, so the cursor is the
  // only feedback the toolkit can still deliver while it happens.
  QApplication::setOverrideCursor(Qt::WaitCursor);
  {
    this->Populate();
  }
  QApplication::restoreOverrideCursor();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsm::FitAll()
{
  if ( m_view.IsNull() )
    return;

  m_view->FitAll(0.01, false);
  m_view->ZFitAll();
  m_view->Redraw();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsm::paintEvent(QPaintEvent*)
{
  this->initViewer();

  if ( m_view.IsNull() )
    return;

  if ( m_bFitPending )
  {
    m_bFitPending = false;
    this->FitAll(); // By paint time the viewport size is final.
  }

  m_view->Redraw();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsm::resizeEvent(QResizeEvent*)
{
  if ( m_view.IsNull() )
    return;

  // The invalidation comes first: MustBeResized() redraws on the spot, and a
  // view that still holds a valid cached image would have that redraw reuse it
  // at the old extents.
  m_view->Invalidate();
  m_view->MustBeResized();
}

//-----------------------------------------------------------------------------

QPoint asiUI_ViewerAsm::toBacking(const QPoint& pt) const
{
  if ( m_view.IsNull() || m_view->Window().IsNull() )
    return pt;

  const Graphic3d_Vec2d backingPt =
    m_view->Window()->ConvertPointToBacking( Graphic3d_Vec2d( pt.x(), pt.y() ) );

  return QPoint( (int) backingPt.x(), (int) backingPt.y() );
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsm::mousePressEvent(QMouseEvent* evt)
{
  if ( m_view.IsNull() )
    return;

  const QPoint pt = this->toBacking( evt->pos() );

  m_prevPt  = pt;
  m_pressPt = pt;

  if ( evt->button() == Qt::LeftButton )
    m_view->StartRotation( pt.x(), pt.y() );
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsm::mouseMoveEvent(QMouseEvent* evt)
{
  if ( m_view.IsNull() )
    return;

  const QPoint pt = this->toBacking( evt->pos() );

  if ( evt->buttons() & Qt::LeftButton )
  {
    m_view->Rotation( pt.x(), pt.y() );
  }
  else if ( evt->buttons() & Qt::MiddleButton )
  {
    // Qt's Y axis points down, V3d's up.
    m_view->Pan( pt.x() - m_prevPt.x(), m_prevPt.y() - pt.y() );
  }
  else
  {
    // No button pressed: dynamic highlighting.
    m_ctx->MoveTo(pt.x(), pt.y(), m_view, true);
  }

  m_prevPt = pt;
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsm::mouseReleaseEvent(QMouseEvent* evt)
{
  if ( m_view.IsNull() || m_ctx.IsNull() )
    return;

  if ( evt->button() != Qt::LeftButton )
    return;

  const QPoint pt = this->toBacking( evt->pos() );

  // Tell a click from the end of a rotation.
  if ( ( pt - m_pressPt ).manhattanLength() > ClickThresholdPx )
    return;

  m_ctx->MoveTo( pt.x(), pt.y(), m_view, false );
  //
  m_ctx->SelectDetected( ( evt->modifiers() & Qt::ShiftModifier )
                           ? AIS_SelectionScheme_XOR
                           : AIS_SelectionScheme_Replace );

  // The selection changed inside the context, so the scene has to be told to
  // re-fit its bounding box around it.
  if ( !m_scene.IsNull() )
    m_scene->UpdateSelectionBox(false);

  m_view->Redraw();

  emit selectionChanged();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsm::contextMenuEvent(QContextMenuEvent* evt)
{
  if ( m_view.IsNull() || m_ctx.IsNull() )
    return;

  // Right-clicking with nothing selected is read as "act on what is under the
  // cursor", which saves a left click. An existing selection is left alone:
  // the user who has just assembled a multiple selection means to act on all
  // of it, and a right click must not silently reduce it to one occurrence.
  if ( !m_ctx->NbSelected() )
  {
    const QPoint pt = this->toBacking( evt->pos() );

    m_ctx->MoveTo( pt.x(), pt.y(), m_view, false );
    m_ctx->SelectDetected(AIS_SelectionScheme_Replace);

    if ( !m_scene.IsNull() )
      m_scene->UpdateSelectionBox(false);

    m_view->Redraw();

    emit selectionChanged();
  }

  // Logical units, deliberately: the position travels to the owner, which maps
  // it to global coordinates to place a menu. Only what goes into the view is
  // converted to device pixels.
  emit contextMenuRequested( evt->pos() );
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsm::wheelEvent(QWheelEvent* evt)
{
  if ( m_view.IsNull() )
    return;

  const int delta = evt->angleDelta().y();
  //
  if ( !delta )
    return;

  m_view->SetZoom( delta > 0 ? 1.1 : 1.0/1.1 );
  m_view->Redraw();
}
