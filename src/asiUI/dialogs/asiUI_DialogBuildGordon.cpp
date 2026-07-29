//-----------------------------------------------------------------------------
// Created on: 13 April 2023
//-----------------------------------------------------------------------------
// Copyright (c) 2023-present, Krylova Elizaveta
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
#include "asiUI_DialogBuildGordon.h"

// asiUI includes
#include "asiUI_SelectFile.h"

// asiAlgo includes
#include "asiAlgo_BuildGordonSurf.h"
#include <asiAlgo_AppSurfUtils.h>
#include <asiAlgo_PlateOnEdges.h>

// asiEngine includes
#include <asiEngine_Part.h>

// asiVisu includes
#include <asiVisu_PartNodeInfo.h>
#include <asiVisu_PartPrs.h>
#include <asiVisu_PrsManager.h>
#include <asiVisu_Selection.h>

// Qt includes
#include <Standard_WarningsDisable.hxx>
//
#include <QCloseEvent>
#include <QFile>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QToolButton>
#include <QFormLayout>
//
#include <Standard_WarningsRestore.hxx>

// OpenCascade includes
#include <BRep_Builder.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <TopoDS.hxx>

// VTK includes
#include <vtkActor.h>
#include <vtkActor2D.h>
#include <vtkCellArray.h>
#include <vtkLabeledDataMapper.h>
#include <vtkPoints.h>
#include <vtkPolyData.h>
#include <vtkPolyDataMapper.h>
#include <vtkPolyLine.h>
#include <vtkProperty.h>
#include <vtkRenderer.h>
#include <vtkTextProperty.h>

//-----------------------------------------------------------------------------

#define CONTROL_EDIT_WIDTH 80
#define CONTROL_BTN_WIDTH 150
#define CONTROL_TBL_WIDTH 350

static const char* const image0_data[] = {
"48 48 10 1",
". c None",
"a c #000000",
"g c #008200",
"h c #008284",
"e c #840000",
"b c #0f9edb",
"c c #848284",
"# c #c6c3c6",
"d c #52cbff",
"f c #ffffff",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
".......................#aa......................",
".......................abb...............#aaac..",
".......................abb.............cbdbabda.",
"..ccccccccc#####abdddddddddbbeeaa#.caabbbb...#dc",
"..ddddddddddddddddddddd#####ddddbbbaaaebba....ba",
"..bbbbbbbbdddddddddddd#ffff#dddbbbeaaegbba....ba",
"..fcccaaabbbbbddddddd##ffff#dcbbeeaaaeabbb...#d#",
"..........caaebbbbdddd#fff##dcbbaeaeabaebbbaeda.",
"............#aegbbbdddd####dcbbeaaeebegaaaaaa#..",
"..............aaaabbbbdd###bbbeeaaaac...........",
"...............#aeaeebbbbbbbbbebaa..............",
"..................aeeaeebbbbbeac................",
"...................#aaeebeeaac..................",
"......................cbbea.....................",
".......................dba#.....................",
"......................#bbag.....................",
"......................adbaa.....................",
"......................bdbaa.....................",
".....................cddbbea....................",
".....................dddbbaec...................",
"...................cdddddbaaae..................",
"................#bddddddbbeaaaaaf...............",
"................cccccccccbbhb.e.c...............",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................"};

static const char* const image1_data[] = {
"48 48 10 1",
". c None",
"a c #000000",
"g c #008200",
"h c #008284",
"e c #840000",
"b c #0f9edb",
"c c #848284",
"# c #c6c3c6",
"d c #52cbff",
"f c #ffffff",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
".......ddddddddd.................ddddddddd......",
".......ddddddddd.................ddddddddd......",
".......ddd.............................ddd......",
".......ddd.............................ddd......",
".......ddd.............................ddd......",
".......ddd.............fff.............ddd......",
".......ddd.............fff.............ddd......",
".......................fff......................",
".......................fff......................",
".......................fff......................",
".......................fff......................",
".......................fff......................",
"...............fffffffffffffffffff..............",
"...............fffffffffffffffffff..............",
".......................fff......................",
".......................fff......................",
".......................fff......................",
".......................fff......................",
".......................fff......................",
".......ddd.............fff.............ddd......",
".......ddd.............fff.............ddd......",
".......ddd.............................ddd......",
".......ddd.............................ddd......",
".......ddd.............................ddd......",
".......ddddddddd.................ddddddddd......",
".......ddddddddd.................ddddddddd......",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",
"................................................",};

//-----------------------------------------------------------------------------

asiUI_DialogBuildGordon::asiUI_DialogBuildGordon(const Handle(asiEngine_Model)&     model,
                                                 asiUI_ViewerPart*                  pViewer,
                                                 ActAPI_ProgressEntry               progress,
                                                 ActAPI_PlotterEntry                plotter,
                                                 QWidget*                           parent)
: QDialog             (parent),
  m_pViewer           (pViewer),
  m_model             (model),
  m_blockPointsChange (false),
  m_pProfileSelector  (nullptr),
  m_pGuideSelector    (nullptr),
  m_bDiagnostics      (false),
  m_progress          (progress),
  m_plotter           (plotter)
{
  // Main layout.
  m_pMainLayout = new QVBoxLayout();

  // Group box for edge constraints.
  QGroupBox* pGroupEConstraints = new QGroupBox("Edge constraints");

  // Group box for advanced settings.
  // NOTE: Disabled for now. The "Advanced" group has no functional controls yet
  //       (the only candidate, "Num. discr. points", is not consumed by
  //       asiAlgo_BuildGordonSurf). Kept commented out so it can be easily
  //       recovered once advanced parameters are actually needed. See the
  //       "Advanced." layout block and the addWidget() call below.
  //QGroupBox* pGroupAdvanced = new QGroupBox("Advanced");

  // Buttons frame.
  QFrame* pButtonsFrame = new QFrame;

  // Diagnostics frame.
  QFrame* pDiagnosticsFrame = new QFrame;

  // Selected profiles.
  m_widgets.pProfiles = new asiUI_LineEdit();

  // Selected guides.
  m_widgets.pGuides = new asiUI_LineEdit();

  // Number of Discr Points.
  // NOTE: Disabled together with the "Advanced" group box (see above).
  //QValidator *validator     = new QIntValidator();
  //m_widgets.pNumDiscrPoints = new asiUI_LineEdit();
  //m_widgets.pNumDiscrPoints->setValidator(validator);

  // Diagnostics dumps.
  m_widgets.pDiagnostics = new QCheckBox;

  //---------------------------------------------------------------------------
  // Buttons
  //---------------------------------------------------------------------------

  m_widgets.pApply = new QPushButton("Apply");
  m_widgets.pApply->setFocusPolicy( Qt::NoFocus );

  auto icon = QIcon(QPixmap((const char**)image1_data));
  m_widgets.pChooseProfile = new QPushButton();
  m_widgets.pChooseProfile->setIcon( QIcon(QPixmap((const char**)image1_data)) );
  m_widgets.pChooseProfile->setMaximumWidth(35);

  m_widgets.pChooseGuides = new QPushButton();
  m_widgets.pChooseGuides->setIcon( QIcon(QPixmap((const char**)image1_data)) );
  m_widgets.pChooseGuides->setMaximumWidth(35);

  m_widgets.pHighlightProfile = new QPushButton("Show");
  m_widgets.pHighlightProfile->setFocusPolicy( Qt::NoFocus );
  m_widgets.pHighlightProfile->setMaximumWidth(45);
  m_widgets.pHighlightProfile->setToolTip("Highlight the specified profile edges in the viewer");

  m_widgets.pHighlightGuides = new QPushButton("Show");
  m_widgets.pHighlightGuides->setFocusPolicy( Qt::NoFocus );
  m_widgets.pHighlightGuides->setMaximumWidth(45);
  m_widgets.pHighlightGuides->setToolTip("Highlight the specified guide edges in the viewer");

  m_widgets.pClose = new QPushButton("Close");
  m_widgets.pClose->setFocusPolicy( Qt::NoFocus );

  // Sizing.
  m_widgets.pApply->setMaximumWidth(CONTROL_BTN_WIDTH);
  m_widgets.pClose->setMaximumWidth(CONTROL_BTN_WIDTH);

  // Reaction.
  connect( m_widgets.pChooseProfile,    SIGNAL( clicked() ),
           this,                        SLOT  ( onProfile() ) );
  connect( m_widgets.pChooseGuides,     SIGNAL( clicked() ),
           this,                        SLOT  ( onGuide() ) );
  connect( m_widgets.pHighlightProfile, SIGNAL( clicked() ),
           this,                        SLOT  ( onHighlightProfiles() ) );
  connect( m_widgets.pHighlightGuides,  SIGNAL( clicked() ),
           this,                        SLOT  ( onHighlightGuides() ) );
  connect( m_widgets.pApply,         SIGNAL( clicked() ),
           this,                     SLOT  ( onApply() ) );
  connect( m_widgets.pClose,         SIGNAL( clicked() ),
           this,                     SLOT  ( close  () ) );
  connect( m_widgets.pDiagnostics,   SIGNAL( clicked() ),
           this,                     SLOT  ( onDiagnostics() ) );

  //---------------------------------------------------------------------------
  // Layout
  //---------------------------------------------------------------------------

  // Edge constraints.
  {
    QGridLayout* pGrid = new QGridLayout(pGroupEConstraints);
    pGrid->setSpacing(10);
    //
    pGrid->addWidget(new QLabel("Profiles"),      0, 0);
    pGrid->addWidget(m_widgets.pProfiles,         0, 1);
    pGrid->addWidget(m_widgets.pChooseProfile,    0, 2);
    pGrid->addWidget(m_widgets.pHighlightProfile, 0, 3);
    //
    pGrid->addWidget(new QLabel("Guides"),        1, 0);
    pGrid->addWidget(m_widgets.pGuides,           1, 1);
    pGrid->addWidget(m_widgets.pChooseGuides,     1, 2);
    pGrid->addWidget(m_widgets.pHighlightGuides,  1, 3);
    //
    pGrid->setColumnStretch(0, 0);
    pGrid->setColumnStretch(1, 1);
    pGrid->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  }

  // Advanced.
  // NOTE: Disabled for now (empty group box). Kept for easy recovery — see the
  //       NOTE next to the pGroupAdvanced declaration above.
#if 0
  {
    QVBoxLayout* pAdvLayout     = new QVBoxLayout(pGroupAdvanced);
    QFrame*      pGridFrameTop  = new QFrame;

    pAdvLayout->setAlignment(Qt::AlignTop);

    QLabel* pNumPtsLbl = new QLabel("Num. discr. points");

    // Top grid.
    QGridLayout* pGridLayoutTop = new QGridLayout(pGridFrameTop);
    pGridLayoutTop->setSpacing(10);
    pGridLayoutTop->setContentsMargins(10, 0, 10, 0);
    //
    pGridLayoutTop->addWidget(pNumPtsLbl,                0, 0);
    pGridLayoutTop->addWidget(m_widgets.pNumDiscrPoints, 0, 1);

    pAdvLayout->addWidget(pGridFrameTop);
  }
#endif

  // Layout with diagnostics.
  {
    QLabel* pDiagnosticsLbl = new QLabel("Visual dumps");

    QHBoxLayout* pDiagnosticsLayout = new QHBoxLayout(pDiagnosticsFrame);
    //
    pDiagnosticsLayout->addWidget(pDiagnosticsLbl);
    pDiagnosticsLayout->addWidget(m_widgets.pDiagnostics);
    pDiagnosticsLayout->addStretch(1);

    pDiagnosticsLayout->setSpacing(10);
    pDiagnosticsLayout->setContentsMargins(10, 10, 10, 0);
  }

  // Layout for buttons.
  {
    QHBoxLayout* pButtonsLayout = new QHBoxLayout(pButtonsFrame);
    pButtonsLayout->setSpacing(10);
    //
    pButtonsLayout->addWidget(m_widgets.pApply);
    pButtonsLayout->addWidget(m_widgets.pClose);
  }

  // Selectors.
  m_pProfileSelector = new asiUI_DialogBuildGordonSelectEdges(m_model, this, m_pViewer, true);
  m_pGuideSelector   = new asiUI_DialogBuildGordonSelectEdges(m_model, this, m_pViewer, false);

  //---------------------------------------------------------------------------
  // Main layout
  //---------------------------------------------------------------------------

  // Configure main layout.
  m_pMainLayout->addWidget(pGroupEConstraints);
  //m_pMainLayout->addWidget(pGroupAdvanced); // Disabled: empty "Advanced" group (kept for easy recovery).
  m_pMainLayout->addWidget(pDiagnosticsFrame);
  m_pMainLayout->addWidget(pButtonsFrame);
  //
  m_pMainLayout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  m_pMainLayout->setContentsMargins(10, 10, 10, 10);

  // Set good initial size.
  this->setMinimumSize( QSize(150, 250) );

  this->setLayout(m_pMainLayout);
  this->setWindowModality(Qt::NonModal);
  this->setWindowTitle("Build Gordon surface");
  this->setWindowIcon( QIcon( QPixmap( (const char**) image0_data ) ) );
}

//-----------------------------------------------------------------------------

asiUI_DialogBuildGordon::~asiUI_DialogBuildGordon()
{}

//-----------------------------------------------------------------------------

void asiUI_DialogBuildGordon::grabPickedEdges(bool isProfile)
{
  if ( !m_model || !m_pViewer )
    return;

  this->show();

  asiEngine_Part partApi( m_model, m_pViewer->PrsMgr() );

  // Get selected edges.
  const std::vector<int>& eids = isProfile ? m_pProfileSelector->CachedEdgeIds
                                           : m_pGuideSelector->CachedEdgeIds;
  //
  Handle(asiAlgo_AAG) aag = partApi.GetAAG();
  //
  if ( aag.IsNull() )
  {
    m_progress.SendLogMessage(LogWarn(Normal) << "Active part is null. Please, load a model before setting edge constraints.");
    return;
  }

  const TopTools_IndexedMapOfShape& allEdges = aag->RequestMapOfEdges();

  // Collect edges.
  BRep_Builder bbuilder;
  TopoDS_Compound edgeComp;
  bbuilder.MakeCompound(edgeComp);
  //
  QStringList edgeIds;
  for ( const auto edgeId : eids )
  {
    if ( edgeId >= 1 && edgeId <= allEdges.Extent() )
    {
      bbuilder.Add( edgeComp, allEdges(edgeId) );
      edgeIds.append( QString::number(edgeId) );
    }
    else
    {
      m_progress.SendLogMessage(LogWarn(Normal) << "Edge with ID %1 does not exist in the model."
                                                << edgeId);
    }
  }

  if (isProfile)
  {
    m_widgets.pProfiles->setText(edgeIds.join(" "));
  }
  else
  {
    m_widgets.pGuides->setText(edgeIds.join(" "));
  }
}

//-----------------------------------------------------------------------------

void asiUI_DialogBuildGordon::onHighlightProfiles()
{
  this->highlightEdges( m_widgets.pProfiles->text() );
}

//-----------------------------------------------------------------------------

void asiUI_DialogBuildGordon::onHighlightGuides()
{
  this->highlightEdges( m_widgets.pGuides->text() );
}

//-----------------------------------------------------------------------------

void asiUI_DialogBuildGordon::highlightEdges(const QString& idsText)
{
  if ( !m_model || !m_pViewer )
    return;

  asiEngine_Part partApi( m_model, m_pViewer->PrsMgr() );

  Handle(asiAlgo_AAG) aag = partApi.GetAAG();
  //
  if ( aag.IsNull() )
  {
    m_progress.SendLogMessage(LogWarn(Normal) << "Active part is null. Please, load a model before "
                                                 "highlighting edges.");
    return;
  }

  const TopTools_IndexedMapOfShape& allEdges = aag->RequestMapOfEdges();

  // Parse the 1-based edge indices the same way as onApply().
  TColStd_PackedMapOfInteger edgeIndices;
  //
  QStringList eidList = idsText.split(QRegularExpression("[\\D]+"), Qt::SkipEmptyParts);
  //
  for ( const auto& eidStr : eidList )
  {
    const int eid = eidStr.toInt();

    if ( (eid > 0) && ( eid <= allEdges.Extent() ) )
      edgeIndices.Add(eid);
    else
      m_progress.SendLogMessage( LogWarn(Normal) << "Edge index %1 is out of range [1, %2]."
                                                 << eid << allEdges.Extent() );
  }

  if ( edgeIndices.IsEmpty() )
  {
    m_progress.SendLogMessage(LogWarn(Normal) << "No valid edges to highlight.");
    return;
  }

  partApi.HighlightEdges(edgeIndices);
}

//-----------------------------------------------------------------------------

void asiUI_DialogBuildGordon::onApply()
{
  if ( !m_model || !m_pViewer )
    return;

  /* ==================
   *  Read information.
   * ================== */

  asiEngine_Part partApi( m_model, m_pViewer->PrsMgr() );

  Handle(asiAlgo_AAG) aag = partApi.GetAAG();

  std::vector<TopoDS_Edge> profiles;
  std::vector<TopoDS_Edge> guides;

  if ( !aag.IsNull() )
  {
    const TopTools_IndexedMapOfShape& allEdges = aag->RequestMapOfEdges();

    // Read profiles indices.
    QStringList eidList = m_widgets.pProfiles->text().split(QRegularExpression("[\\D]+"), Qt::SkipEmptyParts);
    //
    for ( const auto& eidStr : eidList )
    {
      const int eid = eidStr.toInt();

      if ( (eid > 0) && ( eid <= allEdges.Extent() ) )
      {
        const TopoDS_Shape& edge = allEdges.FindKey(eid);
        profiles.push_back(TopoDS::Edge(edge));
      }
      else
      {
        m_progress.SendLogMessage( LogErr(Normal) << "Input index %1 is out of range [1, %2]."
                                                  << eid << allEdges.Extent() );
      }
    }

    // Read guides indices.
    QStringList eidGList = m_widgets.pGuides->text().split(QRegularExpression("[\\D]+"), Qt::SkipEmptyParts);
    //
    for ( const auto& eidStr : eidGList )
    {
      const int eid = eidStr.toInt();

      if ( (eid > 0) && ( eid <= allEdges.Extent() ) )
      {
        const TopoDS_Shape& edge = allEdges.FindKey(eid);
        guides.push_back(TopoDS::Edge(edge));
      }
      else
      {
        m_progress.SendLogMessage( LogErr(Normal) << "Input index %1 is out of range [1, %2]."
                                                  << eid << allEdges.Extent() );
      }
    }
  }

  // Read num of discr points.
  /* ==========
   *  GORDON
   * ========== */

  Handle(Geom_BSplineSurface) resSurf;
  TopoDS_Face                 resFace;

  // Build Gordon surface.
  asiAlgo_BuildGordonSurf buildGordon( m_progress, m_bDiagnostics ? m_plotter : nullptr );
  //
  if ( !buildGordon.Build(profiles, guides, resSurf, resFace) )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "Cannot build Gordon surface.");
  }

  if ( !resSurf.IsNull() )
    m_plotter.DRAW_SURFACE(resSurf, Color_Default, "gordonSurf");

  if ( !resFace.IsNull() )
    m_plotter.DRAW_SHAPE(resFace, Color_Default, "gordonFace");
}

//-----------------------------------------------------------------------------

void asiUI_DialogBuildGordon::onProfile()
{
  this->hide();
  //
  m_pProfileSelector->activate();
  m_pProfileSelector->show();
}

//-----------------------------------------------------------------------------

void asiUI_DialogBuildGordon::onGuide()
{
  this->hide();
  //
  m_pGuideSelector->activate();
  m_pGuideSelector->show();
}

//-----------------------------------------------------------------------------

void asiUI_DialogBuildGordon::onDiagnostics()
{
  m_bDiagnostics = m_widgets.pDiagnostics->isChecked();
}

//-----------------------------------------------------------------------------

void asiUI_DialogBuildGordon::closeEvent(QCloseEvent* evt)
{
  // Clean up the transient preview polylines drawn during edge selection.
  if ( m_pProfileSelector )
    m_pProfileSelector->clearPath();
  //
  if ( m_pGuideSelector )
    m_pGuideSelector->clearPath();

  QDialog::closeEvent(evt);
}

//-----------------------------------------------------------------------------

asiUI_DialogBuildGordonSelectEdges::asiUI_DialogBuildGordonSelectEdges(const Handle(asiEngine_Model)& model,
                                                                       asiUI_DialogBuildGordon*       mainDialog,
                                                                       asiUI_ViewerPart*              pViewer,
                                                                       bool                           isProfile,
                                                                       QWidget*                       parent)
: QDialog      (parent),
  m_model      (model),
  m_mainDialog (mainDialog),
  m_pViewer    (pViewer),
  m_isProfile  (isProfile)
{
  m_mainDialog->hide();

  // Main layout.
  m_pMainLayout = new QVBoxLayout();

  // Group box for parameters.
  QFrame* bButtonsFrameAC = new QFrame;

  //---------------------------------------------------------------------------
  // Selected edge IDs (read-only, but copyable)
  //---------------------------------------------------------------------------

  m_widgets.pEdgeIds = new asiUI_LineEdit();
  m_widgets.pEdgeIds->setReadOnly(true);
  m_widgets.pEdgeIds->setPlaceholderText("Pick edges in the viewer...");

  //---------------------------------------------------------------------------
  // Buttons
  //---------------------------------------------------------------------------

  m_widgets.pApply = new QPushButton("Apply");
  m_widgets.pApply->setFocusPolicy( Qt::NoFocus );

  m_widgets.pClose = new QPushButton("Close");
  m_widgets.pClose->setFocusPolicy( Qt::NoFocus );

  // Sizing.
  m_widgets.pApply->setMinimumWidth(CONTROL_BTN_WIDTH);
  m_widgets.pClose->setMinimumWidth(CONTROL_BTN_WIDTH);

  // Reaction.
  connect( m_widgets.pApply, SIGNAL ( clicked() ),
           this,             SLOT   ( onApply() ) );
  connect( m_widgets.pClose, SIGNAL ( clicked() ),
           this,             SLOT   ( onCancel() ) );
  connect( m_pViewer,        SIGNAL ( edgePicked(asiVisu_ActorPickerResult*) ),
           this,             SLOT   ( onEdgePicked(asiVisu_ActorPickerResult*) ) );

  // Layout for buttons.
  {
    QHBoxLayout* pButtonsLayout = new QHBoxLayout(bButtonsFrameAC);
    pButtonsLayout->setSpacing(10);
    //
    pButtonsLayout->addWidget(m_widgets.pApply);
    pButtonsLayout->addWidget(m_widgets.pClose);
  }

  //---------------------------------------------------------------------------
  // Main layout
  //---------------------------------------------------------------------------

  // Configure main layout.
  m_pMainLayout->addWidget(new QLabel(m_isProfile ? "Selected profile edge IDs" : "Selected guide edge IDs"));
  m_pMainLayout->addWidget(m_widgets.pEdgeIds);
  m_pMainLayout->addWidget(bButtonsFrameAC);
  //
  m_pMainLayout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  m_pMainLayout->setContentsMargins(10, 10, 10, 10);

  // Set good initial size.
  this->setMinimumSize( QSize(260, 120) );
  this->setLayout(m_pMainLayout);
  this->setWindowModality(Qt::NonModal);
  this->setWindowFlag(Qt::WindowStaysOnTopHint);
  this->setWindowTitle("Choose edges");
  this->setWindowIcon( QIcon( QPixmap( (const char**) image1_data ) ) );
}

//------------------------------------------------------------------------------

asiUI_DialogBuildGordonSelectEdges::~asiUI_DialogBuildGordonSelectEdges()
{
  this->clearPath();
}

//------------------------------------------------------------------------------

vtkRenderer* asiUI_DialogBuildGordonSelectEdges::renderer() const
{
  if ( !m_pViewer || !m_pViewer->PrsMgr() )
    return nullptr;

  return m_pViewer->PrsMgr()->GetRenderer();
}

//------------------------------------------------------------------------------

void asiUI_DialogBuildGordonSelectEdges::clearPath()
{
  vtkRenderer* ren = this->renderer();
  //
  if ( ren && ( m_pathActor.GetPointer() || m_labelActor.GetPointer() ) )
  {
    if ( m_pathActor.GetPointer() )
      ren->RemoveActor(m_pathActor);
    //
    if ( m_labelActor.GetPointer() )
      ren->RemoveActor(m_labelActor);

    if ( m_pViewer )
      m_pViewer->Repaint();
  }
}

//------------------------------------------------------------------------------

void asiUI_DialogBuildGordonSelectEdges::activate()
{
  // Reset the cached selection.
  this->CachedEdgeIds.clear();
  this->CachedEdgeIdsMap.Clear();

  // Clear the read-only field.
  if ( m_widgets.pEdgeIds )
    m_widgets.pEdgeIds->clear();

  // Remove the preview path left over from a previous activation.
  this->clearPath();

  if ( !m_pViewer || !m_pViewer->PrsMgr() )
    return;

  // Clear any existing selection and switch the viewer to edge-selection mode.
  m_pViewer->PrsMgr()->SetSelectionMode(SelectionMode_Edge);

  // Edges live on the contour actor: make it pickable and the main (faces)
  // actor non-pickable, exactly as the "Edges" button of the Part controls
  // does. Without this the part keeps the pickability of the previous
  // selection mode and edges cannot be picked.
  Handle(asiVisu_PartPrs)
    prs = Handle(asiVisu_PartPrs)::DownCast( m_pViewer->PrsMgr()->GetPresentation( m_model->GetPartNode() ) );
  //
  if ( !prs.IsNull() )
  {
    prs->MainActor()->SetPickable(0);
    prs->ContourActor()->SetPickable(1);
  }
}

//------------------------------------------------------------------------------

void asiUI_DialogBuildGordonSelectEdges::updatePath()
{
  // Refresh the read-only field with the selected edge IDs (in selection order).
  QStringList ids;
  for ( const auto eid : this->CachedEdgeIds )
    ids.append( QString::number(eid) );
  //
  if ( m_widgets.pEdgeIds )
    m_widgets.pEdgeIds->setText( ids.join(" ") );

  vtkRenderer* ren = this->renderer();
  //
  if ( !ren || m_model->GetPartNode().IsNull() || m_model->GetPartNode()->GetAAG().IsNull() )
    return;

  // Section colour, shared by the path polyline and the index labels.
  double rr, gg, bb;
  //
  if ( m_isProfile ) { rr = 1.0; gg = 0.4; bb = 0.7; } // Pink.
  else               { rr = 0.6; gg = 0.2; bb = 0.8; } // Violet.

  // Collect, in selection order, the first-parameter point ("local zero") and
  // the midpoint of every selected edge.
  const TopTools_IndexedMapOfShape&
    allEdges = m_model->GetPartNode()->GetAAG()->RequestMapOfEdges();

  std::vector<gp_XYZ> firstPts, midPts;
  //
  for ( const auto eid : this->CachedEdgeIds )
  {
    if ( eid < 1 || eid > allEdges.Extent() )
      continue;

    BRepAdaptor_Curve bac( TopoDS::Edge( allEdges(eid) ) );
    firstPts.push_back( bac.Value( bac.FirstParameter() ).XYZ() );
    const double midParam = 0.5*( bac.FirstParameter() + bac.LastParameter() );
    midPts.push_back( bac.Value(midParam).XYZ() );
  }

  /* ------------------------------------------------------------------------ *
   *  Transient section-index labels (0..N-1), one at each curve's local zero.
   * ------------------------------------------------------------------------ */

  if ( firstPts.empty() )
  {
    if ( m_labelActor.GetPointer() )
      m_labelActor->SetVisibility(0);
  }
  else
  {
    vtkSmartPointer<vtkPoints>    lblPoints = vtkSmartPointer<vtkPoints>::New();
    vtkSmartPointer<vtkCellArray> lblVerts  = vtkSmartPointer<vtkCellArray>::New();
    //
    for ( const auto& p : firstPts )
    {
      const vtkIdType id = lblPoints->InsertNextPoint( p.X(), p.Y(), p.Z() );
      lblVerts->InsertNextCell(1, &id);
    }
    //
    vtkSmartPointer<vtkPolyData> lblData = vtkSmartPointer<vtkPolyData>::New();
    lblData->SetPoints(lblPoints);
    lblData->SetVerts(lblVerts);

    // Lazily create the labels actor/mapper. The label of each point is its id,
    // i.e. the 0-based selection index of the section.
    if ( m_labelMapper.GetPointer() == nullptr )
    {
      m_labelMapper = vtkSmartPointer<vtkLabeledDataMapper>::New();
      m_labelMapper->SetLabelModeToLabelIds();
      m_labelMapper->SetLabelFormat("%d");
      //
      vtkTextProperty* tprop = m_labelMapper->GetLabelTextProperty();
      tprop->SetColor(rr, gg, bb); // Same colour as the path polyline.
      tprop->SetFontSize(16);
      tprop->BoldOn();
      tprop->ShadowOn();

      m_labelActor = vtkSmartPointer<vtkActor2D>::New();
      m_labelActor->SetMapper(m_labelMapper);
      m_labelActor->SetPickable(0); // Must not interfere with edge picking.
    }
    //
    m_labelMapper->SetInputData(lblData);
    m_labelActor->SetVisibility(1);
    //
    if ( !ren->HasViewProp(m_labelActor) )
      ren->AddActor(m_labelActor);
  }

  /* ------------------------------------------------------------------------ *
   *  Transient preview polyline through the section midpoints.
   * ------------------------------------------------------------------------ */

  // A polyline needs at least two points; otherwise hide the preview.
  if ( midPts.size() < 2 )
  {
    if ( m_pathActor.GetPointer() )
      m_pathActor->SetVisibility(0);
    //
    m_pViewer->Repaint();
    return;
  }

  // Build the polyline poly-data.
  vtkSmartPointer<vtkPoints> points = vtkSmartPointer<vtkPoints>::New();
  //
  for ( const auto& p : midPts )
    points->InsertNextPoint( p.X(), p.Y(), p.Z() );
  //
  vtkSmartPointer<vtkPolyLine> polyLine = vtkSmartPointer<vtkPolyLine>::New();
  polyLine->GetPointIds()->SetNumberOfIds( (vtkIdType) midPts.size() );
  //
  for ( size_t i = 0; i < midPts.size(); ++i )
    polyLine->GetPointIds()->SetId( (vtkIdType) i, (vtkIdType) i );
  //
  vtkSmartPointer<vtkCellArray> cells = vtkSmartPointer<vtkCellArray>::New();
  cells->InsertNextCell(polyLine);
  //
  vtkSmartPointer<vtkPolyData> polyData = vtkSmartPointer<vtkPolyData>::New();
  polyData->SetPoints(points);
  polyData->SetLines(cells);

  // Lazily create the transient actor/mapper and add it to the renderer.
  if ( m_pathActor.GetPointer() == nullptr )
  {
    m_pathMapper = vtkSmartPointer<vtkPolyDataMapper>::New();

    m_pathActor = vtkSmartPointer<vtkActor>::New();
    m_pathActor->SetMapper(m_pathMapper);
    m_pathActor->SetPickable(0); // Must not interfere with edge picking.
    m_pathActor->GetProperty()->SetLineWidth(3.0);
    m_pathActor->GetProperty()->SetColor(rr, gg, bb);
  }

  m_pathMapper->SetInputData(polyData);
  m_pathActor->SetVisibility(1);
  //
  if ( !ren->HasViewProp(m_pathActor) )
    ren->AddActor(m_pathActor);

  m_pViewer->Repaint();
}

//------------------------------------------------------------------------------

void asiUI_DialogBuildGordonSelectEdges::onApply()
{
  this->accept();

  m_mainDialog->grabPickedEdges(m_isProfile);

  this->hide();
}

//------------------------------------------------------------------------------

void asiUI_DialogBuildGordonSelectEdges::onCancel()
{
  this->reject();
  this->hide();
  m_mainDialog->show();
}

//------------------------------------------------------------------------------

void asiUI_DialogBuildGordonSelectEdges::onEdgePicked(asiVisu_ActorPickerResult* pickRes)
{
  if ( !this->isVisible() )
    return; // Do not react on selection if invisible.

  // Get interactive selection from the viewer.
  Handle(asiVisu_CellPickerResult)
    cellPickerResult = Handle(asiVisu_CellPickerResult)::DownCast(pickRes);
  //
  TColStd_PackedMapOfInteger
    pickedGids = cellPickerResult->GetPickedElementIds();
  //
  if ( pickedGids.IsEmpty() )
  {
    this->CachedEdgeIdsMap.Clear();
    this->CachedEdgeIds.clear();
    this->updatePath();
    return;
  }

  // Get sub-shapes map to map global IDs.
  const TopTools_IndexedMapOfShape&
    allSubShapes = m_model->GetPartNode()->GetAAG()->RequestMapOfSubShapes();

  // Get map of edges to map "pedigree" edge IDs.
  const TopTools_IndexedMapOfShape&
    allEdges = m_model->GetPartNode()->GetAAG()->RequestMapOfEdges();

  // Turn picked global IDs to edge IDs.
  TColStd_PackedMapOfInteger pickedEids;
  //
  for ( TColStd_PackedMapOfInteger::Iterator git(pickedGids); git.More(); git.Next() )
  {
    const int gid = git.Key();

    // Get sub-shape.
    const TopoDS_Shape& subShape = allSubShapes(gid);

    // Get edge index.
    const int eid = allEdges.FindIndex(subShape);

    pickedEids.Add(eid);
  }

  // Get rid of possibly unpicked edges.
  auto it = std::begin(this->CachedEdgeIds);
  //
  while ( it != std::end(this->CachedEdgeIds) )
  {
    if ( !pickedEids.Contains(*it) )
    {
      this->CachedEdgeIdsMap.Remove(*it);
      it = this->CachedEdgeIds.erase(it);
    }
    else
    {
      it++;
    }
  }

  // Add only new IDs.
  pickedEids.Subtract(this->CachedEdgeIdsMap);
  //
  for ( TColStd_PackedMapOfInteger::Iterator git(pickedEids); git.More(); git.Next() )
  {
    const int eid = git.Key();

    this->CachedEdgeIds.push_back(eid);
    this->CachedEdgeIdsMap.Add(eid);
  }

  // Refresh the read-only field and the path polyline.
  this->updatePath();
}
