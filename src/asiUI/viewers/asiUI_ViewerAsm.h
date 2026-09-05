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

#ifndef asiUI_ViewerAsm_h
#define asiUI_ViewerAsm_h

// asiUI includes
#include <asiUI.h>

// asiVisuAsm includes
#include <asiVisuAsm_Scene.h>

// Active Data includes
#include <ActAPI_IProgressNotifier.h>

// OCCT includes
#include <V3d_View.hxx>
#include <V3d_Viewer.hxx>

// Qt includes
#pragma warning(push, 0)
#include <QPoint>
#include <QWidget>
#pragma warning(pop)

#pragma warning(disable : 4251)

//-----------------------------------------------------------------------------

//! Minimal AIS-based viewer for CAD assemblies.
//!
//! This widget hosts an OCCT `V3d_View` on its own native window and renders an
//! `asiVisuAsm_Scene` built for an XDE document. It is deliberately independent
//! of `asiUI_Viewer`, whose base class carries a VTK presentation manager.
class asiUI_EXPORT asiUI_ViewerAsm : public QWidget
{
  Q_OBJECT

public:

  //! Ctor.
  //! \param[in] doc      the XDE document to visualize.
  //! \param[in] progress the progress notifier.
  //! \param[in] parent   the parent widget.
  asiUI_ViewerAsm(const Handle(asiAsm::xde::Doc)& doc,
                  ActAPI_ProgressEntry            progress = nullptr,
                  QWidget*                        parent   = nullptr);

  //! Dtor.
  virtual ~asiUI_ViewerAsm();

public:

  //! \return the visualized scene.
  const Handle(asiVisuAsm_Scene)& GetScene() const
  {
    return m_scene;
  }

  //! \return the underlying V3d view.
  const Handle(V3d_View)& GetView() const
  {
    return m_view;
  }

  //! Rebuilds the scene from the document.
  //! \param[in] fitCamera the Boolean flag indicating whether to fit
  //!                      the camera to the result.
  void Populate(const bool fitCamera = true);

  //! Fits the camera to the scene contents.
  void FitAll();

public:

  //! Qt paints nothing here: OpenGL owns the surface.
  virtual QPaintEngine* paintEngine() const override
  {
    return nullptr;
  }

  virtual QSize sizeHint() const override
  {
    return QSize(750, 500);
  }

signals:

  //! Emitted after the selection has changed in the 3D scene.
  void selectionChanged();

  //! Emitted when the user asks for a context menu in the 3D scene. The menu
  //! itself is built by the owner: it is the one that knows which commands
  //! make sense for the current selection.
  //! \param[in] pos position of the request, in the coordinates of this widget.
  void contextMenuRequested(QPoint pos);

protected slots:

  //! Builds the scene. Invoked once, from the event loop, right after the
  //! widget has been shown and laid out.
  void onPopulate();

protected:

  virtual void showEvent         (QShowEvent*)    override;
  virtual void paintEvent        (QPaintEvent*)   override;
  virtual void resizeEvent       (QResizeEvent*)  override;
  virtual void mousePressEvent   (QMouseEvent*)   override;
  virtual void mouseReleaseEvent (QMouseEvent*)   override;
  virtual void mouseMoveEvent    (QMouseEvent*)   override;
  virtual void wheelEvent        (QWheelEvent*)   override;
  virtual void contextMenuEvent  (QContextMenuEvent*) override;

protected:

  //! Creates the graphic driver, the viewer, the view and the interactive
  //! context. Called lazily on the first paint event, when the native window
  //! handle is guaranteed to exist.
  void initViewer();

  //! Converts a widget-local point from the logical units Qt reports events in
  //! into the device pixels the view is measured in. The two differ on any
  //! screen scaled above 100%, and since Qt 6 that scaling is always on.
  //! \param[in] pt the point to convert.
  //! \return the converted point.
  QPoint toBacking(const QPoint& pt) const;

protected:

  Handle(V3d_Viewer)             m_viewer; //!< AIS viewer.
  Handle(V3d_View)               m_view;   //!< AIS view.
  Handle(AIS_InteractiveContext) m_ctx;    //!< AIS interactive context.
  Handle(asiVisuAsm_Scene)       m_scene;  //!< Assembly scene.
  Handle(asiAsm::xde::Doc)       m_doc;    //!< Visualized document.

  //! Previous mouse position, in device pixels (for pan/rotate deltas).
  QPoint m_prevPt;

  //! Mouse position at button press, in device pixels (to tell click from drag).
  QPoint m_pressPt;

  //! Whether the scene has already been built. The build is triggered by the
  //! first show event and must not be repeated on subsequent ones.
  bool m_bPopulated;

  //! Whether the camera still has to be fitted to the scene. The fit is
  //! deferred to the next paint event, which is the first moment at which the
  //! viewport size is known to be final.
  bool m_bFitPending;

  ActAPI_ProgressEntry m_progress; //!< Progress notifier.

};

#pragma warning(default : 4251)

#endif
