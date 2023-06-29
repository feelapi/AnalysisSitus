//-----------------------------------------------------------------------------
// Created on: 24 March 2026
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
#include <asiUI_DialogConvertToBezier.h>

// asiAlgo includes
#include <asiAlgo_ConvertToBezier.h>

// asiEngine includes
#include <asiEngine_Part.h>

// OCCT includes
#include <BRep_Tool.hxx>
#include <GeomConvert.hxx>
#include <TopoDS.hxx>

// Qt includes
#include <Standard_WarningsDisable.hxx>
//
#include <QGroupBox>
#include <QLabel>
//
#include <Standard_WarningsRestore.hxx>

//-----------------------------------------------------------------------------

#define CONTROL_EDIT_WIDTH 100
#define CONTROL_BTN_WIDTH 150

//-----------------------------------------------------------------------------

asiUI_DialogConvertToBezier::asiUI_DialogConvertToBezier(const Handle(asiEngine_Model)& model,
                                                         asiUI_ViewerPart*              pViewer,
                                                         ActAPI_ProgressEntry           progress,
                                                         ActAPI_PlotterEntry            plotter,
                                                         QWidget*                       parent)
: QDialog    (parent),
  m_pViewer  (pViewer),
  m_model    (model),
  m_progress (progress),
  m_plotter  (plotter)
{
  // Main layout.
  m_pMainLayout = new QVBoxLayout();

  // Group boxes.
  QGroupBox* pGroupInput    = new QGroupBox("Input geometry");
  QGroupBox* pGroupAdvanced = new QGroupBox("Advanced");

  // Controls.
  m_widgets.pFaces = new asiUI_LineEdit();
  m_widgets.pEdges = new asiUI_LineEdit();

  m_widgets.pApprox   = new QCheckBox;
  m_widgets.pSimplify = new QCheckBox;
  m_widgets.pSimplify->setChecked(true);

  QValidator* validator = new QDoubleValidator(this);
  m_widgets.pTol = new asiUI_LineEdit();
  m_widgets.pTol->setValidator(validator);
  m_widgets.pTol->setText("0.001");

  //---------------------------------------------------------------------------
  // Buttons
  //---------------------------------------------------------------------------

  m_widgets.pApply = new QPushButton("Apply");
  m_widgets.pApply->setFocusPolicy( Qt::NoFocus );
  m_widgets.pApply->setMaximumWidth(CONTROL_BTN_WIDTH);

  m_widgets.pClose = new QPushButton("Close");
  m_widgets.pClose->setFocusPolicy( Qt::NoFocus );
  m_widgets.pClose->setMaximumWidth(CONTROL_BTN_WIDTH);

  // Reaction.
  connect( m_widgets.pApply,    SIGNAL( clicked() ),       this, SLOT( onApply() ) );
  connect( m_widgets.pClose,    SIGNAL( clicked() ),       this, SLOT( close()  ) );
  connect( m_widgets.pSimplify, SIGNAL( toggled(bool) ),   m_widgets.pTol, SLOT( setEnabled(bool) ) );

  //---------------------------------------------------------------------------
  // Layout
  //---------------------------------------------------------------------------

  // Input geometry.
  {
    QGridLayout* pGrid = new QGridLayout(pGroupInput);
    pGrid->setSpacing(10);
    //
    pGrid->addWidget(new QLabel("Faces"), 0, 0);
    pGrid->addWidget(m_widgets.pFaces,    0, 1);
    //
    pGrid->addWidget(new QLabel("Edges"), 1, 0);
    pGrid->addWidget(m_widgets.pEdges,    1, 1);
    //
    pGrid->setColumnStretch(0, 0);
    pGrid->setColumnStretch(1, 1);
    pGrid->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  }

  // Advanced.
  {
    QGridLayout* pGrid = new QGridLayout(pGroupAdvanced);
    pGrid->setSpacing(10);
    //
    pGrid->addWidget(new QLabel("Approximate"),         0, 0);
    pGrid->addWidget(m_widgets.pApprox,                 0, 1);
    //
    pGrid->addWidget(new QLabel("Simplify"),            1, 0);
    pGrid->addWidget(m_widgets.pSimplify,               1, 1);
    //
    pGrid->addWidget(new QLabel("Simplification tol"),  2, 0);
    pGrid->addWidget(m_widgets.pTol,                    2, 1);
    //
    pGrid->setColumnStretch(0, 0);
    pGrid->setColumnStretch(1, 1);
    pGrid->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  }

  // Buttons.
  QFrame*      pButtonsFrame  = new QFrame;
  QHBoxLayout* pButtonsLayout = new QHBoxLayout(pButtonsFrame);
  pButtonsLayout->setSpacing(10);
  //
  pButtonsLayout->addWidget(m_widgets.pApply);
  pButtonsLayout->addWidget(m_widgets.pClose);

  //---------------------------------------------------------------------------
  // Main layout
  //---------------------------------------------------------------------------

  m_pMainLayout->addWidget(pGroupInput);
  m_pMainLayout->addWidget(pGroupAdvanced);
  m_pMainLayout->addWidget(pButtonsFrame);
  //
  m_pMainLayout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  m_pMainLayout->setContentsMargins(10, 10, 10, 10);

  this->setLayout(m_pMainLayout);
  this->setWindowModality(Qt::NonModal);
  this->setWindowTitle("Convert to Bezier");

  // Connect viewer signals.
  if ( m_pViewer )
  {
    connect( m_pViewer, SIGNAL ( facePicked(asiVisu_ActorPickerResult*) ),
             this,      SLOT   ( onFacePicked() ) );

    connect( m_pViewer, SIGNAL ( edgePicked(asiVisu_ActorPickerResult*) ),
             this,      SLOT   ( onEdgePicked() ) );
  }
}

//-----------------------------------------------------------------------------

asiUI_DialogConvertToBezier::~asiUI_DialogConvertToBezier()
{}

//-----------------------------------------------------------------------------

void asiUI_DialogConvertToBezier::onFacePicked()
{
  if ( !m_model || !m_pViewer )
    return;

  asiEngine_Part partApi( m_model, m_pViewer->PrsMgr() );

  // Get selected faces.
  TColStd_PackedMapOfInteger fids;
  partApi.GetHighlightedFaces(fids);
  //
  Handle(asiAlgo_AAG) aag = partApi.GetAAG();
  //
  if ( aag.IsNull() )
  {
    m_progress.SendLogMessage(LogWarn(Normal) << "Active part is null. Please load a CAD model.");
    return;
  }

  const TopTools_IndexedMapOfShape& allFaces = aag->GetMapOfFaces();

  // Collect face IDs.
  QStringList faceIds;
  //
  for ( TColStd_PackedMapOfInteger::Iterator fit(fids); fit.More(); fit.Next() )
  {
    const int faceId = fit.Key();

    if ( faceId >= 1 && faceId <= allFaces.Extent() )
    {
      faceIds.append( QString::number(faceId) );
    }
    else
    {
      m_progress.SendLogMessage(LogWarn(Normal) << "Face with ID %1 does not exist in the model."
                                                << faceId);
    }
  }

  m_widgets.pFaces->setText(faceIds.join(" "));
}

//-----------------------------------------------------------------------------

void asiUI_DialogConvertToBezier::onEdgePicked()
{
  if ( !m_model || !m_pViewer )
    return;

  asiEngine_Part partApi( m_model, m_pViewer->PrsMgr() );

  // Get selected edges.
  TColStd_PackedMapOfInteger eids;
  partApi.GetHighlightedEdges(eids);
  //
  Handle(asiAlgo_AAG) aag = partApi.GetAAG();
  //
  if ( aag.IsNull() )
  {
    m_progress.SendLogMessage(LogWarn(Normal) << "Active part is null. Please load a CAD model.");
    return;
  }

  const TopTools_IndexedMapOfShape& allEdges = aag->RequestMapOfEdges();

  // Collect edge IDs.
  QStringList edgeIds;
  //
  for ( TColStd_PackedMapOfInteger::Iterator eit(eids); eit.More(); eit.Next() )
  {
    const int edgeId = eit.Key();

    if ( edgeId >= 1 && edgeId <= allEdges.Extent() )
    {
      edgeIds.append( QString::number(edgeId) );
    }
    else
    {
      m_progress.SendLogMessage(LogWarn(Normal) << "Edge with ID %1 does not exist in the model."
                                                << edgeId);
    }
  }

  m_widgets.pEdges->setText(edgeIds.join(" "));
}

//-----------------------------------------------------------------------------

void asiUI_DialogConvertToBezier::onApply()
{
  if ( !m_model || !m_pViewer )
    return;

  asiEngine_Part partApi( m_model, m_pViewer->PrsMgr() );

  Handle(asiAlgo_AAG) aag = partApi.GetAAG();
  //
  if ( aag.IsNull() )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "Active part is null.");
    return;
  }

  const bool   toApprox  = m_widgets.pApprox->isChecked();
  const bool   toSimplfy = m_widgets.pSimplify->isChecked();
  const double tol       = m_widgets.pTol->text().toDouble();

  const TopTools_IndexedMapOfShape& allFaces = aag->GetMapOfFaces();
  const TopTools_IndexedMapOfShape& allEdges = aag->RequestMapOfEdges();

  // Prepare converter.
  asiAlgo_ConvertToBezier converter(m_progress, m_plotter);

  /* ====================
   *  Surface conversion.
   * ==================== */

  QStringList fidList = m_widgets.pFaces->text().split(QRegularExpression("[\\D]+"), Qt::SkipEmptyParts);
  //
  for ( const auto& fidStr : fidList )
  {
    const int fid = fidStr.toInt();

    if ( (fid < 1) || ( fid > allFaces.Extent() ) )
    {
      m_progress.SendLogMessage( LogErr(Normal) << "Face index %1 is out of range [1, %2]."
                                                << fid << allFaces.Extent() );
      continue;
    }

    const TopoDS_Face& face = TopoDS::Face( allFaces(fid) );

    Handle(Geom_Surface) surf = BRep_Tool::Surface(face);
    //
    if ( surf.IsNull() )
    {
      m_progress.SendLogMessage(LogErr(Normal) << "Surface of face %1 is null." << fid);
      continue;
    }

    // Convert.
    Handle(Geom_Surface) converted = converter.Perform(surf, toApprox);
    //
    if ( converted.IsNull() )
    {
      m_progress.SendLogMessage(LogErr(Normal) << "Conversion failed for face %1." << fid);
      continue;
    }

    // Simplify by knot removal if requested.
    if ( toSimplfy )
    {
      Handle(Geom_BSplineSurface)
        bsurf = Handle(Geom_BSplineSurface)::DownCast(converted);
      //
      if ( !bsurf.IsNull() )
      {
        Handle(Geom_BSplineSurface) simplified = converter.Simplify(bsurf, tol);
        //
        if ( !simplified.IsNull() )
          converted = simplified;
      }
    }

    m_progress.SendLogMessage(LogInfo(Normal) << "Face %1: max deviation %2."
                                              << fid << converter.GetMaxError());

    TCollection_ExtendedString resName("face_");
    resName += fid;
    resName += "_B";

    m_plotter.REDRAW_SURFACE(resName, converted, Color_Default);
  }

  /* ==================
   *  Curve conversion.
   * ================== */

  QStringList eidList = m_widgets.pEdges->text().split(QRegularExpression("[\\D]+"), Qt::SkipEmptyParts);
  //
  for ( const auto& eidStr : eidList )
  {
    const int eid = eidStr.toInt();

    if ( (eid < 1) || ( eid > allEdges.Extent() ) )
    {
      m_progress.SendLogMessage( LogErr(Normal) << "Edge index %1 is out of range [1, %2]."
                                                << eid << allEdges.Extent() );
      continue;
    }

    const TopoDS_Edge& edge = TopoDS::Edge( allEdges(eid) );

    double f, l;
    Handle(Geom_Curve) curve = BRep_Tool::Curve(edge, f, l);
    //
    if ( curve.IsNull() )
    {
      m_progress.SendLogMessage(LogErr(Normal) << "Curve of edge %1 is null." << eid);
      continue;
    }

    // Convert.
    Handle(Geom_Curve) converted = converter.Perform(curve);
    //
    if ( converted.IsNull() )
    {
      m_progress.SendLogMessage(LogErr(Normal) << "Conversion failed for edge %1." << eid);
      continue;
    }

    // Simplify by knot removal if requested.
    if ( toSimplfy )
    {
      Handle(Geom_BSplineCurve)
        bcurve = GeomConvert::CurveToBSplineCurve(converted);
      //
      if ( !bcurve.IsNull() )
      {
        Handle(Geom_BSplineCurve) simplified = converter.Simplify(bcurve, tol);
        //
        if ( !simplified.IsNull() )
          converted = simplified;
      }
    }

    m_progress.SendLogMessage(LogInfo(Normal) << "Edge %1: max deviation %2."
                                              << eid << converter.GetMaxError());

    TCollection_ExtendedString resName("edge_");
    resName += eid;
    resName += "_B";

    m_plotter.REDRAW_CURVE(resName, converted, Color_Default, true);
  }
}
