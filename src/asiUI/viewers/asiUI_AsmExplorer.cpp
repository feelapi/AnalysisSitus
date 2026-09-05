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
#include <asiUI_AsmExplorer.h>

// asiAsm includes
#include <asiAsm_XdeFindDirtyParts.h>

// asiUI includes
#include <asiUI_XdeUtils.h>

// OCCT includes
#include <NCollection_Map.hxx>

// Qt includes
#pragma warning(push, 0)
#include <QAction>
#include <QMenu>
#include <QPainter>
#include <QPolygonF>
#include <QShortcut>
#include <QToolBar>
#include <QVBoxLayout>
#pragma warning(pop)

using namespace asiAsm::xde;

//-----------------------------------------------------------------------------

namespace
{
  //! Size of the palette icons, in pixels.
  const int IconSz = 24;

  //! Common palette. The three blues are the same lit-from-above triple the
  //! "open in 3D" button of the assembly panel uses, so that a cube reads as
  //! the same object wherever it appears.
  const QColor Edge    (225, 240, 250);
  const QColor CubeTop (125, 200, 240);
  const QColor CubeLf  ( 70, 135, 185);
  const QColor CubeRt  ( 95, 165, 215);
  const QColor Danger  (200,  85,  75);
  const QColor Amber   (235, 190,  90);

  //! \return a transparent pixmap of the palette size.
  QPixmap MakePm()
  {
    QPixmap pm(IconSz, IconSz);
    pm.fill(Qt::transparent);
    return pm;
  }

  //! Paints an isometric cube.
  //!
  //! The silhouette of a cube seen from the standard isometric direction is a
  //! hexagon, and its three visible faces meet in the centre. Each face can be
  //! pushed away from that centre along its own outward direction, which is
  //! what turns the same drawing into an exploded one.
  //!
  //! \param[in,out] p       painter to draw with.
  //! \param[in]     c       center of the cube.
  //! \param[in]     r       circumradius of the silhouette.
  //! \param[in]     explode distance to push the faces apart.
  void PaintCube(QPainter&      p,
                 const QPointF& c,
                 const double   r,
                 const double   explode)
  {
    const double cos30 = 0.866;

    const QPointF top   ( c.x(),               c.y() - r         );
    const QPointF upRt  ( c.x() + cos30*r,     c.y() - 0.5*r     );
    const QPointF loRt  ( c.x() + cos30*r,     c.y() + 0.5*r     );
    const QPointF bottom( c.x(),               c.y() + r         );
    const QPointF loLf  ( c.x() - cos30*r,     c.y() + 0.5*r     );
    const QPointF upLf  ( c.x() - cos30*r,     c.y() - 0.5*r     );

    // Outward directions of the three faces.
    const QPointF dTop  (             0,  -explode        );
    const QPointF dLeft ( -cos30*explode,  0.5*explode   );
    const QPointF dRight(  cos30*explode,  0.5*explode   );

    QPolygonF faceTop;   faceTop   << top + dTop << upRt + dTop << c + dTop << upLf + dTop;
    QPolygonF faceLeft;  faceLeft  << upLf + dLeft << c + dLeft << bottom + dLeft << loLf + dLeft;
    QPolygonF faceRight; faceRight << upRt + dRight << loRt + dRight << bottom + dRight << c + dRight;

    QPen pen(Edge, 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);

    p.setPen(pen);
    //
    p.setBrush(CubeTop); p.drawPolygon(faceTop);
    p.setBrush(CubeLf);  p.drawPolygon(faceLeft);
    p.setBrush(CubeRt);  p.drawPolygon(faceRight);
  }

  //! Delete part: a waste bin.
  QIcon MakeDeleteIcon()
  {
    QPixmap  pm = MakePm();
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);

    p.setPen( QPen(Edge, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin) );

    // Handle.
    QPolygonF handle;
    handle << QPointF(8.5, 6) << QPointF(10, 3.5) << QPointF(14, 3.5) << QPointF(15.5, 6);
    //
    p.setBrush(Qt::NoBrush);
    p.drawPolyline(handle);

    // Lid.
    p.setBrush(Danger);
    p.drawRoundedRect(QRectF(4, 6, 16, 2.6), 1.2, 1.2);

    // Body.
    QPolygonF body;
    body << QPointF(6, 9.5) << QPointF(18, 9.5) << QPointF(16.4, 20.5) << QPointF(7.6, 20.5);
    //
    p.drawPolygon(body);

    // Slats.
    p.setPen( QPen(Edge, 1.1, Qt::SolidLine, Qt::RoundCap) );
    p.drawLine( QPointF(10.2, 12), QPointF(10.5, 18) );
    p.drawLine( QPointF(13.8, 12), QPointF(13.5, 18) );

    p.end(); // A QPixmap must not be used while a painter is active on it.

    return QIcon(pm);
  }

  //! Find junk items: a magnifier hunting a bug.
  QIcon MakeFindJunkIcon()
  {
    QPixmap  pm = MakePm();
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);

    // Crumbs under the glass: junk is what is left of a part, not a shape.
    p.setPen(Qt::NoPen);
    p.setBrush(Amber);
    //
    p.drawEllipse( QPointF(10.4,  8.0), 1.3, 1.3 );
    p.drawEllipse( QPointF(14.2,  7.6), 1.0, 1.0 );
    p.drawEllipse( QPointF(12.4, 11.4), 1.2, 1.2 );

    // Lens.
    p.setBrush(Qt::NoBrush);
    p.setPen( QPen(Edge, 1.8) );
    p.drawEllipse( QPointF(12.4, 9.4), 5.8, 5.8 );

    // Handle.
    p.setPen( QPen(Edge, 2.4, Qt::SolidLine, Qt::RoundCap) );
    p.drawLine( QPointF(16.5, 13.5), QPointF(20.5, 17.5) );

    // The bug being hunted, alongside the glass rather than under it: the
    // command looks for the defective parts, and this is what it is after.
    const QPointF bug(6.4, 17.6);

    p.setPen( QPen(Edge, 0.9, Qt::SolidLine, Qt::RoundCap) );
    //
    for ( int side = -1; side <= 1; side += 2 )
    {
      const double sx = side;

      // Legs.
      p.drawLine( bug + QPointF(sx*2.3, -1.9), bug + QPointF(sx*4.1, -3.0) );
      p.drawLine( bug + QPointF(sx*2.6,  0.2), bug + QPointF(sx*4.6,  0.6) );
      p.drawLine( bug + QPointF(sx*2.2,  2.1), bug + QPointF(sx*3.9,  3.3) );

      // Antennae.
      p.drawLine( bug + QPointF(sx*0.7, -4.3), bug + QPointF(sx*2.0, -5.8) );
    }

    // Body and head.
    p.setPen( QPen(Edge, 1.0) );
    p.setBrush(Danger);
    p.drawEllipse(bug, 2.7, 3.2);
    //
    p.setBrush( QColor(150, 60, 55) );
    p.drawEllipse( bug + QPointF(0, -3.7), 1.4, 1.2 );

    // Split between the wings.
    p.drawLine( bug + QPointF(0, -2.4), bug + QPointF(0, 3.0) );

    p.end(); // A QPixmap must not be used while a painter is active on it.

    return QIcon(pm);
  }

  //! Explode compounds: a cube whose faces have been pushed apart.
  QIcon MakeExplodeIcon()
  {
    QPixmap  pm = MakePm();
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);

    PaintCube(p, QPointF(12, 12), 8.2, 2.2);

    p.end(); // A QPixmap must not be used while a painter is active on it.

    return QIcon(pm);
  }
}

//-----------------------------------------------------------------------------

asiUI_AsmExplorer::asiUI_AsmExplorer(const Handle(Doc)&                    doc,
                                     const Handle(asiUI_CommonFacilities)& cf,
                                     QWidget*                              parent)
: QMainWindow    ( parent ),
  m_doc          ( doc ),
  m_cf           ( cf ),
  m_progress     ( cf.IsNull() ? nullptr : cf->Progress ),
  m_pBrowser     ( nullptr ),
  m_pParts       ( nullptr ),
  m_pTabs        ( nullptr ),
  m_pBrowserDock ( nullptr ),
  m_pViewer      ( nullptr ),
  m_bSyncing     ( false )
{
  // The 3D view and its commands are one thing, so they share a central widget
  // instead of the view taking the centre and the commands going into the
  // window's toolbar area. There the bar would stretch across the docks as
  // well, reading as a menu bar of the whole window rather than as something
  // belonging to the viewer.
  QWidget*     pCentral    = new QWidget(this);
  QVBoxLayout* pCentralLay = new QVBoxLayout(pCentral);
  //
  pCentralLay->setContentsMargins(0, 0, 0, 0);
  pCentralLay->setSpacing(0);

  // The viewer is created with its final owner as parent straight away.
  // `asiUI_ViewerAsm` renders into a native window whose handle is captured on
  // its first show event; reparenting it after that point would invalidate the
  // handle, and building the hierarchy top-down keeps that from ever becoming
  // a possibility.
  m_pViewer = new asiUI_ViewerAsm( doc, cf.IsNull() ? nullptr : cf->Progress, pCentral );
  //
  pCentralLay->addWidget(m_pViewer, 1);
  //
  this->setCentralWidget(pCentral);

  // The lists live in a dock, so that they can be floated, moved to the other
  // side, or closed altogether.
  m_pBrowserDock = new QDockWidget("Structure", this);
  //
  m_pBrowserDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
  m_pBrowserDock->setFeatures(QDockWidget::DockWidgetMovable   |
                              QDockWidget::DockWidgetFloatable |
                              QDockWidget::DockWidgetClosable);

  m_pTabs = new QTabWidget(m_pBrowserDock);

  m_pBrowser = new asiUI_XdeBrowser(doc, cf, m_pTabs);
  m_pBrowser->Populate();

  // Column 2 ("Serial ID") is the index of the node in the assembly graph:
  // useful when debugging the graph, but of no interest here, and it competes
  // for width with the names. Hidden locally, so that the standalone XDE
  // browser opened by `asm-xde-browse` keeps showing it.
  m_pBrowser->hideColumn(2);

  // Several occurrences can be worked with at once. The 3D view already
  // supports Shift-picking, so the tree is brought up to the same capability
  // rather than being the weaker of the two.
  m_pBrowser->setSelectionMode(QAbstractItemView::ExtendedSelection);

  // The tree carries several columns, so too narrow a dock leaves every name
  // clipped. It opens at a width where it is actually readable.
  m_pBrowser->setMinimumWidth(260);

  // The same document seen from the other end: the tree answers "what is this
  // occurrence", the parts list answers "how many of this part are there".
  m_pParts = new asiUI_XdePartsBrowser(doc, cf, m_pTabs);
  m_pParts->Populate();

  m_pTabs->addTab(m_pBrowser, "Scene");
  m_pTabs->addTab(m_pParts,   "Parts");
  //
  m_pBrowserDock->setWidget(m_pTabs);
  //
  this->addDockWidget(Qt::LeftDockWidgetArea, m_pBrowserDock);
  this->resizeDocks( QList<QDockWidget*>() << m_pBrowserDock,
                     QList<int>()          << 380,
                     Qt::Horizontal );

  // Visibility commands.
  QToolBar* pToolBar = new QToolBar(pCentral);
  //
  pToolBar->setToolButtonStyle(Qt::ToolButtonTextOnly);
  pToolBar->setMovable(false);
  pToolBar->setFloatable(false);

  pToolBar->addAction( "Show all", this, SLOT( onShowAll() ) )
          ->setToolTip("Show every occurrence");
  //
  pToolBar->addAction( "Hide all", this, SLOT( onHideAll() ) )
          ->setToolTip("Hide every occurrence");
  //
  pToolBar->addSeparator();
  //
  pToolBar->addAction( "Show", this, SLOT( onShowSelected() ) )
          ->setToolTip("Show the selection");
  //
  pToolBar->addAction( "Hide", this, SLOT( onHideSelected() ) )
          ->setToolTip("Hide the selection (Space toggles)");
  //
  pToolBar->addAction( "Show only", this, SLOT( onShowOnly() ) )
          ->setToolTip("Hide everything except the selection");
  //
  pToolBar->addSeparator();
  //
  pToolBar->addAction( "Fit all", this, SLOT( onFitAll() ) )
          ->setToolTip("Fit the camera to what is displayed");

  // Above the view, and only as wide as the view.
  pCentralLay->insertWidget(0, pToolBar);

  // Simplification palette. It sits on the right, vertically, so that it is
  // clearly a different kind of thing from the visibility commands above: those
  // change what is on screen, these change the document.
  QToolBar* pTools = new QToolBar("Simplify", this);
  //
  pTools->setToolButtonStyle(Qt::ToolButtonIconOnly);
  pTools->setIconSize( QSize(::IconSz, ::IconSz) );
  pTools->setMovable(false);
  pTools->setFloatable(false);

  pTools->addAction( ::MakeDeleteIcon(), "Delete part", this, SLOT( onDeleteParts() ) )
        ->setToolTip("Delete part\nRemoves the selected parts with all their occurrences");
  //
  pTools->addAction( ::MakeFindJunkIcon(), "Find junk items", this, SLOT( onFindJunk() ) )
        ->setToolTip("Find junk items\nSelects the parts having no solid or surface geometry");
  //
  pTools->addAction( ::MakeExplodeIcon(), "Explode compounds", this, SLOT( onExplodeCompounds() ) )
        ->setToolTip("Explode compounds\nTurns the compound parts into subassemblies");

  this->addToolBar(Qt::RightToolBarArea, pTools);

  // Two-way selection synchronization.
  connect( m_pBrowser, SIGNAL( nodeSelected() ),
           this,       SLOT  ( onTreeSelectionChanged() ) );
  //
  connect( m_pViewer, SIGNAL( selectionChanged() ),
           this,      SLOT  ( onViewSelectionChanged() ) );
  //
  connect( m_pParts, SIGNAL( partsSelected() ),
           this,     SLOT  ( onPartsSelectionChanged() ) );

  connect( m_pBrowser, SIGNAL( structureChanged() ),
           this,       SLOT  ( onStructureChanged() ) );

  // The 3D view asks for a context menu but does not build one: the commands
  // depend on the document and on the Data Model, neither of which the viewer
  // knows about.
  connect( m_pViewer, SIGNAL( contextMenuRequested(QPoint) ),
           this,      SLOT  ( onViewContextMenu(QPoint) ) );

  // Space toggles the visibility of the current selection. The shortcut is
  // installed on the explorer with WidgetWithChildren context so that it fires
  // from either pane, and so that it takes Space before the tree widget can
  // interpret it as a selection gesture.
  QShortcut* pToggleVis = new QShortcut(QKeySequence(Qt::Key_Space), this);
  //
  pToggleVis->setContext(Qt::WidgetWithChildrenShortcut);
  //
  connect( pToggleVis, SIGNAL( activated() ),
           this,       SLOT  ( onToggleVisibility() ) );
}

//-----------------------------------------------------------------------------

asiUI_AsmExplorer::~asiUI_AsmExplorer()
{}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onTreeSelectionChanged()
{
  if ( m_bSyncing )
    return;

  const Handle(asiVisuAsm_Scene)& scene = m_pViewer->GetScene();
  //
  if ( scene.IsNull() )
    return; // The viewer builds its scene lazily, shortly after being shown.

  AssemblyItemIds rows;
  m_pBrowser->GetSelectedAssemblyItemIds(rows);

  AssemblyItemIds items;
  this->toSceneItems(rows, items);

  m_bSyncing = true;
  {
    scene->SetSelectedItems(items, true);
  }
  m_bSyncing = false;
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onViewSelectionChanged()
{
  if ( m_bSyncing )
    return;

  const Handle(asiVisuAsm_Scene)& scene = m_pViewer->GetScene();
  //
  if ( scene.IsNull() )
    return;

  AssemblyItemIds items;
  scene->GetSelectedItems(items);

  // The parts list is driven as well: picking an occurrence in 3D is also an
  // answer to "which part is this", and the list is where that is read off.
  PartIds parts;
  //
  if ( !m_doc.IsNull() && !items.IsEmpty() )
    m_doc->GetParts(items, parts, true);

  m_bSyncing = true;
  {
    m_pBrowser->SetSelectedAssemblyItemIds(items);
    m_pParts->SetSelectedParts(parts);
  }
  m_bSyncing = false;
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onViewContextMenu(QPoint pos)
{
  const Handle(asiVisuAsm_Scene)& scene = m_pViewer->GetScene();
  //
  if ( scene.IsNull() )
    return;

  AssemblyItemIds items;
  scene->GetSelectedItems(items);
  //
  if ( items.IsEmpty() )
    return; // A menu with nothing to act upon is worse than no menu.

  QMenu* menu = new QMenu(m_pViewer);
  //
  menu->addAction( ( items.Size() == 1 ) ? "Set as active part"
                                         : "Set as active part (compound)",
                   this, SLOT( onSetActivePartFromView() ) );
  //
  menu->popup( m_pViewer->mapToGlobal(pos) );
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onSetActivePartFromView()
{
  const Handle(asiVisuAsm_Scene)& scene = m_pViewer->GetScene();
  //
  if ( scene.IsNull() || m_doc.IsNull() )
    return;

  AssemblyItemIds items;
  scene->GetSelectedItems(items);
  //
  if ( items.IsEmpty() )
    return;

  /* Unlike the scene tree, which addresses prototypes, the 3D view addresses
     occurrences: what is picked is a part standing in a particular place of
     the assembly. So the shapes are taken located, and several of them are
     glued into a compound which reproduces exactly what the user sees. That
     also rules out the naming service -- it records names against subshapes of
     the unlocated prototype, and neither a located copy nor a compound of
     several parts is the shape those names were written for.
   */

  const TopoDS_Shape shape = m_doc->GetOneShape(items);

  if ( items.Size() > 1 )
    m_progress.SendLogMessage( LogNotice(Normal) << "Activating %1 occurrences as a compound."
                                                 << items.Size() );

  asiUI_XdeUtils::SetActivePart(m_cf, shape, nullptr);
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onPartsSelectionChanged()
{
  if ( m_bSyncing )
    return;

  const Handle(asiVisuAsm_Scene)& scene = m_pViewer->GetScene();
  //
  if ( scene.IsNull() || m_doc.IsNull() )
    return;

  PartIds parts;
  m_pParts->GetSelectedParts(parts);

  // A part is a prototype, so selecting it means selecting every occurrence of
  // it: that is the whole point of looking at the assembly this way round.
  AssemblyItemIds rows;
  m_doc->GetAssemblyItemsForParts(parts, rows);

  AssemblyItemIds items;
  this->toSceneItems(rows, items);

  m_bSyncing = true;
  {
    scene->SetSelectedItems(items, true);
    m_pBrowser->SetSelectedAssemblyItemIds(items);
  }
  m_bSyncing = false;
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onToggleVisibility()
{
  const Handle(asiVisuAsm_Scene)& scene = m_pViewer->GetScene();
  //
  if ( scene.IsNull() )
    return;

  AssemblyItemIds items;
  this->collectTargetItems(items);
  //
  if ( items.IsEmpty() )
    return;

  // A mixed selection has no unambiguous "toggle", so one visible occurrence
  // is enough to make the whole gesture a "hide". The selection is then
  // uniformly hidden, and the next Space uniformly shows it.
  bool anyVisible = false;
  //
  for ( AssemblyItemIds::Iterator it(items); it.More(); it.Next() )
  {
    if ( scene->IsVisible( it.Value() ) )
    {
      anyVisible = true;
      break;
    }
  }

  for ( AssemblyItemIds::Iterator it(items); it.More(); it.Next() )
    scene->SetVisible(it.Value(), !anyVisible, false, false);

  scene->GetContext()->UpdateCurrentViewer();

  this->refreshHiddenState();
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::collectTargetItems(AssemblyItemIds& items) const
{
  const Handle(asiVisuAsm_Scene)& scene = m_pViewer->GetScene();
  //
  if ( scene.IsNull() )
    return;

  scene->GetSelectedItems(items);
  //
  if ( !items.IsEmpty() )
    return;

  // Fall back to the tree. Each selected row stands for its whole subtree.
  AssemblyItemIds rows;
  m_pBrowser->GetSelectedAssemblyItemIds(rows);

  this->toSceneItems(rows, items);
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::toSceneItems(const AssemblyItemIds& rows,
                                     AssemblyItemIds&       items) const
{
  const Handle(asiVisuAsm_Scene)& scene = m_pViewer->GetScene();
  //
  if ( scene.IsNull() )
    return;

  NCollection_Map<AssemblyItemId, AssemblyItemId::Hasher> seen;
  //
  for ( AssemblyItemIds::Iterator rit(rows); rit.More(); rit.Next() )
  {
    AssemblyItemIds subtree; 
    scene->GetSubtreeItems(rit.Value(), subtree);

    for ( AssemblyItemIds::Iterator sit(subtree); sit.More(); sit.Next() )
    {
      if ( seen.Add( sit.Value() ) )
        items.Append( sit.Value() );
    }
  }
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::setTargetsVisible(const bool on)
{
  const Handle(asiVisuAsm_Scene)& scene = m_pViewer->GetScene();
  //
  if ( scene.IsNull() )
    return;

  AssemblyItemIds items;
  this->collectTargetItems(items);
  //
  if ( items.IsEmpty() )
    return;

  for ( AssemblyItemIds::Iterator it(items); it.More(); it.Next() )
    scene->SetVisible(it.Value(), on, false, false);

  scene->GetContext()->UpdateCurrentViewer();

  this->refreshHiddenState();
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onShowSelected()
{
  this->setTargetsVisible(true);
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onHideSelected()
{
  this->setTargetsVisible(false);
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onShowAll()
{
  const Handle(asiVisuAsm_Scene)& scene = m_pViewer->GetScene();
  //
  if ( scene.IsNull() )
    return;

  scene->SetVisibleAll(true, true);

  this->refreshHiddenState();
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onHideAll()
{
  const Handle(asiVisuAsm_Scene)& scene = m_pViewer->GetScene();
  //
  if ( scene.IsNull() )
    return;

  scene->SetVisibleAll(false, true);

  this->refreshHiddenState();
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onShowOnly()
{
  const Handle(asiVisuAsm_Scene)& scene = m_pViewer->GetScene();
  //
  if ( scene.IsNull() )
    return;

  AssemblyItemIds items;
  this->collectTargetItems(items);
  //
  if ( items.IsEmpty() )
    return; // Isolating nothing would just blank the view.

  // Hide first, then show: the two steps are batched into one viewer update so
  // that the scene never flashes through an all-hidden state.
  scene->SetVisibleAll(false, false);
  //
  for ( AssemblyItemIds::Iterator it(items); it.More(); it.Next() )
    scene->SetVisible(it.Value(), true, false, false);

  scene->GetContext()->UpdateCurrentViewer();

  this->refreshHiddenState();
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onFitAll()
{
  m_pViewer->FitAll();
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::collectTargetParts(PartIds& parts) const
{
  if ( m_doc.IsNull() )
    return;

  // The parts list is asked first: when it is what the user was working in,
  // its selection is the more direct statement of intent -- a part, not the
  // occurrence that happens to stand for it.
  m_pParts->GetSelectedParts(parts);
  //
  if ( !parts.IsEmpty() )
    return;

  AssemblyItemIds items;
  this->collectTargetItems(items);
  //
  if ( items.IsEmpty() )
    return;

  m_doc->GetParts(items, parts, true);
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::rebuildAll()
{
  m_pBrowser->Populate();
  m_pParts->Populate();

  // The camera is deliberately left alone: simplification changes the
  // structure, not the viewpoint the user had arranged.
  m_pViewer->Populate(false);

  this->refreshHiddenState();

  m_pViewer->update();
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onDeleteParts()
{
  if ( m_doc.IsNull() )
    return;

  PartIds parts;
  this->collectTargetParts(parts);
  //
  if ( parts.IsEmpty() )
  {
    m_progress.SendLogMessage(LogWarn(Normal) << "Nothing is selected to delete.");
    return;
  }

  // Two steps, the same pair the `asm-xde-remove-parts` command runs: the
  // parts go without updating the assemblies, and the cleanup below prunes the
  // subassemblies which have just been emptied and updates the assemblies once,
  // at the end. Updating them in the first step instead would leave the empty
  // subassemblies in the tree.
  if ( !m_doc->RemoveParts(parts, false) )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "Failed to remove the selected parts.");
    return;
  }
  //
  m_doc->RemoveAllEmptyAssemblies();

  m_progress.SendLogMessage( LogNotice(Normal) << "%1 part(s) removed." << parts.Length() );

  this->rebuildAll();
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onFindJunk()
{
  if ( m_doc.IsNull() )
    return;

  // The search is over the whole document: junk is what one has not noticed,
  // so restricting it to the selection would defeat the purpose.
  PartIds junk;
  //
  FindDirtyParts finder(m_doc, true, true, false, true, m_progress);
  //
  if ( !finder.Perform(junk) )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "Failed to look for junk items.");
    return;
  }

  if ( junk.IsEmpty() )
  {
    m_progress.SendLogMessage(LogNotice(Normal) << "No junk items found.");
    return;
  }

  m_progress.SendLogMessage( LogNotice(Normal) << "%1 junk item(s) found." << junk.Length() );

  // Showing the result is selecting it: the parts list is where a part is a
  // row, so the tab is brought forward together with the selection.
  m_pTabs->setCurrentWidget(m_pParts);
  //
  m_pParts->SetSelectedParts(junk);

  // SetSelectedParts() is deliberately silent, so the 3D side is driven here.
  AssemblyItemIds rows, items;
  m_doc->GetAssemblyItemsForParts(junk, rows);
  //
  this->toSceneItems(rows, items);

  const Handle(asiVisuAsm_Scene)& scene = m_pViewer->GetScene();
  //
  if ( scene.IsNull() )
    return;

  m_bSyncing = true;
  {
    scene->SetSelectedItems(items, true);
    m_pBrowser->SetSelectedAssemblyItemIds(items);
  }
  m_bSyncing = false;
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onExplodeCompounds()
{
  if ( m_doc.IsNull() )
    return;

  // ExpandCompounds() expects the parts to start from, not the subassembly
  // that contains them. With nothing selected the whole document is meant:
  // that is the common case for this button, unlike the context menu of the
  // tree, which always acts on a selection.
  AssemblyItemIds seed, leaves;
  m_pBrowser->GetSelectedAssemblyItemIds(seed);
  //
  if ( seed.IsEmpty() )
    m_doc->GetLeafAssemblyItems(leaves);
  else
    m_doc->GetLeafAssemblyItems(seed, leaves);
  //
  if ( leaves.IsEmpty() )
    return;

  m_doc->ExpandCompounds(leaves);

  m_progress.SendLogMessage(LogNotice(Normal) << "Compounds expanded.");

  this->rebuildAll();
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::onStructureChanged()
{
  // Expanding compounds replaces parts with subassemblies, so the occurrences
  // the scene was built from no longer exist. There is nothing incremental to
  // salvage here: the scene is a pure function of the document, so it is
  // simply rebuilt. The camera is deliberately left alone: expanding compounds
  // changes the structure, not the geometry, so refitting would throw away the
  // viewpoint the user had arranged for no reason.
  m_pViewer->Populate(false);

  // Expanding compounds turns parts into subassemblies of new parts, so the
  // list of unique parts is stale for exactly the same reason the scene is.
  m_pParts->Populate();

  this->refreshHiddenState();

  m_pViewer->update();
}

//-----------------------------------------------------------------------------

void asiUI_AsmExplorer::refreshHiddenState()
{
  const Handle(asiVisuAsm_Scene)& scene = m_pViewer->GetScene();
  //
  if ( scene.IsNull() )
    return;

  // The whole scene is rescanned rather than only the items just toggled: the
  // greyed state of a subassembly row depends on all of its descendants, so a
  // local update would have to walk up the tree anyway.
  AssemblyItemIds all, hidden;
  scene->GetItems(all);
  //
  for ( AssemblyItemIds::Iterator it(all); it.More(); it.Next() )
  {
    if ( !scene->IsVisible( it.Value() ) )
      hidden.Append( it.Value() );
  }

  m_pBrowser->SetHiddenItems(hidden);
}
