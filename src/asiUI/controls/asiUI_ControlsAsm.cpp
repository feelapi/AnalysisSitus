//-----------------------------------------------------------------------------
// Created on: 31 July 2026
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
#include <asiUI_ControlsAsm.h>

// asiAlgo includes
#include <asiAlgo_Timer.h>

// Tcl includes
#include <tcl.h>

// Qt includes
#pragma warning(push, 0)
#include <QHBoxLayout>
#include <QPainter>
#include <QPolygonF>
#pragma warning(pop)

//-----------------------------------------------------------------------------

namespace
{
  //! Open the 3D view: a shaded isometric cube.
  //!
  //! The icon is painted rather than loaded, following the toolbar of
  //! asiUI_ViewerPart: the resource bundle carries no icon for "look at this
  //! in 3D", and a solid is the most direct way to say it.
  QIcon MakeViewIcon()
  {
    const int IconSz = 20;

    QPixmap pm(IconSz, IconSz);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);

    // The silhouette of a cube seen from the standard isometric direction is a
    // hexagon; its centre is where the three visible faces meet.
    const QPointF top   ( 10,  2 );
    const QPointF upRt  ( 17,  6 );
    const QPointF loRt  ( 17, 14 );
    const QPointF bottom( 10, 18 );
    const QPointF loLf  (  3, 14 );
    const QPointF upLf  (  3,  6 );
    const QPointF mid   ( 10, 10 );

    QPolygonF faceTop;   faceTop   << top << upRt << mid << upLf;
    QPolygonF faceLeft;  faceLeft  << upLf << mid << bottom << loLf;
    QPolygonF faceRight; faceRight << upRt << loRt << bottom << mid;

    // Three tints of the same hue, so the shape reads as lit from above.
    p.setPen(Qt::NoPen);
    p.setBrush( QColor(125, 200, 240) ); p.drawPolygon(faceTop);
    p.setBrush( QColor( 70, 135, 185) ); p.drawPolygon(faceLeft);
    p.setBrush( QColor( 95, 165, 215) ); p.drawPolygon(faceRight);

    // Outline and the three edges meeting in the middle.
    p.setBrush(Qt::NoBrush);
    p.setPen( QPen(QColor(225, 240, 250), 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin) );
    //
    QPolygonF silhouette;
    silhouette << top << upRt << loRt << bottom << loLf << upLf;
    p.drawPolygon(silhouette);
    //
    p.drawLine(mid, upLf);
    p.drawLine(mid, upRt);
    p.drawLine(mid, bottom);

    return QIcon(pm);
  }

  //! Wraps a filename into Tcl braces.
  //!
  //! Braces suppress substitution altogether, so a path containing spaces,
  //! brackets or a dollar sign reaches the command as a single, literal
  //! argument. Backslashes are turned into forward slashes first, since a
  //! Windows path is otherwise a minefield of escapes.
  TCollection_AsciiString ToTclPath(const QString& filename)
  {
    QString normalized = filename;
    normalized.replace('\\', '/');

    TCollection_AsciiString res("{");
    res += QStr2AsciiStr(normalized);
    res += "}";
    return res;
  }
}

//-----------------------------------------------------------------------------

asiUI_ControlsAsm::asiUI_ControlsAsm(const Handle(asiUI_CommonFacilities)& cf,
                                     QWidget*                              parent)
: QScrollArea (parent),
  m_cf        (cf),
  m_notifier  ( cf.IsNull() ? nullptr : cf->Progress ),
  m_plotter   ( cf.IsNull() ? nullptr : cf->Plotter )
{
  // Main layout.
  m_pMainLayout = new QVBoxLayout;

  // Model selector. Not editable: the names are handed out by the panel
  // itself, so the only meaningful choice here is one of the assemblies that
  // actually exist.
  m_widgets.pModel = new QComboBox;
  m_widgets.pModel->setToolTip("Name of the assembly this panel acts upon");
  m_widgets.pModel->addItem( DefaultModelName() );

  // The explorer sits next to the name it opens.
  m_widgets.pExplore = new QToolButton;
  m_widgets.pExplore->setIcon( ::MakeViewIcon() );
  m_widgets.pExplore->setToolTip("Open this assembly in the 3D viewer");

  // Buttons.
  m_widgets.pLoad     = new QPushButton("Load STEP assembly");
  m_widgets.pSaveSTEP = new QPushButton("Save STEP assembly");
  //
  m_widgets.pSaveSTEP->setToolTip("Write the assembly selected above to a STEP file");

  // The selector takes the width; the button stays the size of its icon.
  QHBoxLayout* pModelLay = new QHBoxLayout;
  pModelLay->setContentsMargins(0, 0, 0, 0);
  //
  pModelLay->addWidget(m_widgets.pModel,   1);
  pModelLay->addWidget(m_widgets.pExplore, 0);

  // Set layout.
  m_pMainLayout->addLayout(pModelLay);
  m_pMainLayout->addWidget(m_widgets.pLoad);
  m_pMainLayout->addWidget(m_widgets.pSaveSTEP);
  //
  m_pMainLayout->setAlignment(Qt::AlignTop);
  //
  QWidget* pMainWidget = new QWidget(this);
  pMainWidget->setLayout(m_pMainLayout);
  //
  this->setWidgetResizable(true);
  this->setFrameStyle(QFrame::NoFrame);
  this->setWidget(pMainWidget);

  // Connect signals to slots.
  connect( m_widgets.pLoad,     SIGNAL( clicked() ), SLOT( onLoad     () ) );
  connect( m_widgets.pSaveSTEP, SIGNAL( clicked() ), SLOT( onSaveSTEP () ) );
  connect( m_widgets.pExplore,  SIGNAL( clicked() ), SLOT( onExplore  () ) );
}

//-----------------------------------------------------------------------------

asiUI_ControlsAsm::~asiUI_ControlsAsm()
{}

//-----------------------------------------------------------------------------

const Handle(asiTcl_Interp)& asiUI_ControlsAsm::interp() const
{
  static Handle(asiTcl_Interp) nullInterp;

  // Read through the facilities on every call: the interpreter is created
  // after the dock widgets are, so there is no moment during construction at
  // which it could have been captured.
  return m_cf.IsNull() ? nullInterp : m_cf->Interp;
}

//-----------------------------------------------------------------------------

TCollection_AsciiString asiUI_ControlsAsm::GetModelName() const
{
  const QString name = m_widgets.pModel->currentText().trimmed();

  return name.isEmpty() ? TCollection_AsciiString( DefaultModelName() )
                        : QStr2AsciiStr(name);
}

//-----------------------------------------------------------------------------

void asiUI_ControlsAsm::collectModelNames(QStringList& names) const
{
  if ( this->interp().IsNull() )
    return;

  // Tcl is the only place that knows the variable names: asiTcl_Interp offers
  // lookup by name but no enumeration, so the interpreter is asked in its own
  // language.
  if ( this->interp()->Eval("info vars") != TCL_OK )
    return;

  const char* pRes = Tcl_GetStringResult( this->interp()->GetTclInterp() );
  //
  if ( !pRes )
    return;

  // 'info vars' yields a space-separated list; the names the asm-xde-*
  // commands create never contain spaces.
  const QStringList candidates =
    QString(pRes).split(QChar(' '), Qt::SkipEmptyParts);

  for ( int i = 0; i < candidates.size(); ++i )
  {
    Handle(asiTcl_Variable)
      var = this->interp()->GetVar( QStr2AsciiStr(candidates[i]).ToCString() );
    //
    if ( var.IsNull() )
      continue; // A plain Tcl variable, not one of ours.

    if ( var->WhatIs() == XdeModelWhatIs() )
      names << candidates[i];
  }

  // 'info vars' reports in hash order, which would make the list reshuffle
  // itself on every refresh.
  names.sort();
}

//-----------------------------------------------------------------------------

TCollection_AsciiString asiUI_ControlsAsm::nextModelName() const
{
  // Any name is free if there is no interpreter to hold it.
  if ( this->interp().IsNull() )
    return TCollection_AsciiString( DefaultModelName() );

  // The check is against all interpreter variables and not just the XDE
  // documents: a name occupied by a variable of another kind is not available
  // either, as loading would overwrite it.
  for ( int idx = 0; ; ++idx )
  {
    TCollection_AsciiString name( DefaultModelName() );
    //
    if ( idx )
      name += idx;

    if ( this->interp()->GetVar( name.ToCString() ).IsNull() )
      return name;
  }
}

//-----------------------------------------------------------------------------

void asiUI_ControlsAsm::onRefreshModels()
{
  QStringList names;
  this->collectModelNames(names);

  // The current choice is preserved whenever it still exists, so that
  // refreshing never silently re-aims the panel at another assembly.
  const QString current = m_widgets.pModel->currentText().trimmed();

  m_widgets.pModel->blockSignals(true);
  {
    m_widgets.pModel->clear();

    // With nothing loaded the selector still shows the name the first load
    // will use, so that it is never empty.
    if ( names.isEmpty() )
      names << DefaultModelName();
    //
    m_widgets.pModel->addItems(names);

    const int idx = m_widgets.pModel->findText(current);
    //
    if ( idx >= 0 )
      m_widgets.pModel->setCurrentIndex(idx);
  }
  m_widgets.pModel->blockSignals(false);
}

//-----------------------------------------------------------------------------

void asiUI_ControlsAsm::showEvent(QShowEvent* evt)
{
  QScrollArea::showEvent(evt);

  // An assembly may have been loaded from the console since the panel was last
  // looked at.
  this->onRefreshModels();
}

//-----------------------------------------------------------------------------

bool asiUI_ControlsAsm::eval(const TCollection_AsciiString& cmd)
{
  if ( this->interp().IsNull() )
  {
    m_notifier.SendLogMessage(LogErr(Normal) << "Tcl interpreter is not available.");
    return false;
  }

  // The command echoes its own diagnostics through the same progress notifier
  // this panel uses, so there is nothing to report here beyond the failure.
  if ( this->interp()->Eval(cmd) != TCL_OK )
  {
    m_notifier.SendLogMessage(LogErr(Normal) << "Command failed: %1." << cmd);
    return false;
  }

  return true;
}

//-----------------------------------------------------------------------------

bool asiUI_ControlsAsm::checkLoaded()
{
  const TCollection_AsciiString name = this->GetModelName();

  if ( !this->interp().IsNull() && !this->interp()->GetVar( name.ToCString() ).IsNull() )
    return true;

  m_notifier.SendLogMessage( LogErr(Normal) << "There is no assembly named '%1'. Load one first."
                                            << name );
  return false;
}

//-----------------------------------------------------------------------------

void asiUI_ControlsAsm::onLoad()
{
  QString filename = asiUI_Common::selectSTEPFile(asiUI_Common::OpenSaveAction_Open);
  //
  if ( filename.isEmpty() )
    return;

  // A fresh name, so that loading a second assembly leaves the first one
  // loaded and still viewable.
  const TCollection_AsciiString name = this->nextModelName();

  TIMER_NEW
  TIMER_GO

  // '-names' asks the reader to keep the product names from the STEP file,
  // without which the scene tree is a list of anonymous rows.
  TCollection_AsciiString cmd("asm-xde-load -model ");
  cmd += name;
  cmd += " -filename ";
  cmd += ::ToTclPath(filename);
  cmd += " -names";
  //
  if ( !this->eval(cmd) )
    return;

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(m_notifier, "Load assembly")

  // The name now denotes a document, and the panel is aimed at what was just
  // loaded.
  this->onRefreshModels();
  //
  const int idx = m_widgets.pModel->findText( AsciiStr2QStr(name) );
  //
  if ( idx >= 0 )
    m_widgets.pModel->setCurrentIndex(idx);

  // Opening the explorer straight away is what the user wanted anyway: loading
  // an assembly and not looking at it is not a workflow. It happens here, in
  // the button's handler, and not in 'asm-xde-load', so that the command keeps
  // working in batch and in scripts exactly as it did.
  TCollection_AsciiString viewCmd("asm-xde-view -model ");
  viewCmd += name;
  //
  this->eval(viewCmd);
}

//-----------------------------------------------------------------------------

void asiUI_ControlsAsm::onSaveSTEP()
{
  if ( !this->checkLoaded() )
    return;

  // The assembly is the one named in the selector, so that what is written is
  // what the panel is pointing at, and not whatever was loaded last.
  const TCollection_AsciiString name = this->GetModelName();

  QString filename = asiUI_Common::selectSTEPFile(asiUI_Common::OpenSaveAction_Save);
  //
  if ( filename.isEmpty() )
    return;

  TIMER_NEW
  TIMER_GO

  TCollection_AsciiString cmd("asm-xde-save-step -model ");
  cmd += name;
  cmd += " -filename ";
  cmd += ::ToTclPath(filename);
  //
  if ( !this->eval(cmd) )
    return;

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(m_notifier, "Save assembly")
}

//-----------------------------------------------------------------------------

void asiUI_ControlsAsm::onExplore()
{
  if ( !this->checkLoaded() )
    return;

  // No '-title': the command names the window after the assembly it shows,
  // which is exactly what is wanted here.
  TCollection_AsciiString cmd("asm-xde-view -model ");
  cmd += this->GetModelName();
  //
  this->eval(cmd);
}
