//-----------------------------------------------------------------------------
// Created on: 25 November 2015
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
#include <asiUI_ControlsPart.h>

// asiUI includes
#include <asiUI_Common.h>
#include <asiUI_DialogSTEP.h>

// asiEngine includes
#include <asiEngine_Part.h>

// asiAlgo includes
#include <asiAlgo_Timer.h>
#include <asiAlgo_Utils.h>

// OCCT includes
#include <BRep_Builder.hxx>

// Tcl includes
#include <tcl.h>

// Qt include
#pragma warning(push, 0)
#include <QGroupBox>
#include <QHBoxLayout>
#pragma warning(pop)

//-----------------------------------------------------------------------------

asiUI_ControlsPart::asiUI_ControlsPart(const Handle(asiEngine_Model)& model,
                                       asiUI_ViewerPart*              pPartViewer,
                                       ActAPI_ProgressEntry           notifier,
                                       ActAPI_PlotterEntry            plotter,
                                       QWidget*                       parent)
//
: QScrollArea    (parent),
  m_model        (model),
  m_partViewer   (pPartViewer),
  m_notifier     (notifier),
  m_plotter      (plotter),
  m_iPrevSelMode (0)
{
  // Main layout.
  m_pMainLayout = new QVBoxLayout();

  // Buttons.
  m_widgets.Load.pSTEP       = new QPushButton("STEP");
  m_widgets.Load.pBRep       = new QPushButton("BREP");
  m_widgets.Load.pBRepAppend = new QPushButton("BREP (+)");
  m_widgets.Load.pIGES       = new QPushButton("IGES");
  m_widgets.Load.pDXF        = new QPushButton("DXF");
  //
  // See t_load::pDXFHost: the wrapper is what carries the tooltip while the
  // button itself is disabled.
  m_widgets.Load.pDXFHost = new QWidget;
  //
  QHBoxLayout* pDxfLay = new QHBoxLayout(m_widgets.Load.pDXFHost);
  pDxfLay->setContentsMargins(0, 0, 0, 0);
  pDxfLay->addWidget(m_widgets.Load.pDXF);
  //
  m_widgets.Save.pSTEP       = new QPushButton("STEP");
  m_widgets.Save.pBRep       = new QPushButton("BREP");
  //
  m_widgets.Select.pFaces    = new QPushButton("Faces");
  m_widgets.Select.pEdges    = new QPushButton("Edges");
  m_widgets.Select.pVertices = new QPushButton("Vertices");
  m_widgets.Select.pNone     = new QPushButton("None");

  // Group box for loading CAD files.
  QGroupBox*   pLoadGroup = new QGroupBox("Load from");
  QVBoxLayout* pLoadLay   = new QVBoxLayout(pLoadGroup);
  //
  pLoadLay->addWidget(m_widgets.Load.pSTEP);
  pLoadLay->addWidget(m_widgets.Load.pBRep);
  pLoadLay->addWidget(m_widgets.Load.pBRepAppend);
  pLoadLay->addWidget(m_widgets.Load.pIGES);
  pLoadLay->addWidget(m_widgets.Load.pDXFHost);

  // Group box for saving CAD files.
  QGroupBox*   pSaveGroup = new QGroupBox("Save to");
  QVBoxLayout* pSaveLay   = new QVBoxLayout(pSaveGroup);
  //
  pSaveLay->addWidget(m_widgets.Save.pSTEP);
  pSaveLay->addWidget(m_widgets.Save.pBRep);

  // Group box for tuning interactive selection.
  QGroupBox*   pSelectGroup = new QGroupBox("Select");
  QVBoxLayout* pSelectLay   = new QVBoxLayout(pSelectGroup);
  //
  pSelectLay->addWidget(m_widgets.Select.pFaces);
  pSelectLay->addWidget(m_widgets.Select.pEdges);
  pSelectLay->addWidget(m_widgets.Select.pVertices);
  pSelectLay->addWidget(m_widgets.Select.pNone);

  // Set main layout.
  m_pMainLayout->addWidget(pLoadGroup);
  m_pMainLayout->addWidget(pSaveGroup);
  m_pMainLayout->addWidget(pSelectGroup);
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
  connect( m_widgets.Load.pSTEP,       SIGNAL( clicked() ), SLOT( onLoadFromSTEP       () ) );
  connect( m_widgets.Load.pBRep,       SIGNAL( clicked() ), SLOT( onLoadFromBRep       () ) );
  connect( m_widgets.Load.pBRepAppend, SIGNAL( clicked() ), SLOT( onLoadFromBRepAppend () ) );
  connect( m_widgets.Load.pIGES,       SIGNAL( clicked() ), SLOT( onLoadFromIGES       () ) );
  connect( m_widgets.Load.pDXF,        SIGNAL( clicked() ), SLOT( onLoadFromDXF        () ) );
  //
  // The DXF reader comes from a plugin which may or may not be there. Nothing
  // can be said about it yet: the interpreter is created after the dock widgets
  // are, so the verdict is deferred to the first show.
  m_widgets.Load.pDXF->setEnabled(false);
  //
  connect( m_widgets.Save.pSTEP,       SIGNAL( clicked() ), SLOT( onSaveToSTEP () ) );
  connect( m_widgets.Save.pBRep,       SIGNAL( clicked() ), SLOT( onSaveToBRep () ) );
  //
  connect( m_widgets.Select.pFaces,    SIGNAL( clicked() ), SLOT( onSelectFaces    () ) );
  connect( m_widgets.Select.pEdges,    SIGNAL( clicked() ), SLOT( onSelectEdges    () ) );
  connect( m_widgets.Select.pVertices, SIGNAL( clicked() ), SLOT( onSelectVertices () ) );
  connect( m_widgets.Select.pNone,     SIGNAL( clicked() ), SLOT( onSelectNone     () ) );
}

//-----------------------------------------------------------------------------

void asiUI_ControlsPart::SetInterp(const Handle(asiTcl_Interp)& interp)
{
  m_interp = interp;

  // The panel may already be on screen by now, in which case the DXF button
  // is still showing the verdict reached without an interpreter.
  this->updateDxfAvailability();
}

//-----------------------------------------------------------------------------

const Handle(asiTcl_Interp)& asiUI_ControlsPart::interp() const
{
  return m_interp;
}

//-----------------------------------------------------------------------------

bool asiUI_ControlsPart::hasCommand(const char* cmd) const
{
  if ( this->interp().IsNull() )
    return false;

  // The interpreter is asked in its own language: 'info commands' yields the
  // name back if it is registered, and an empty string if it is not. Going
  // through asiTcl_Interp::GetAvailableCommands() would mean building and
  // scanning the whole command list for a single lookup.
  TCollection_AsciiString query("info commands ");
  query += cmd;
  //
  if ( this->interp()->Eval(query) != TCL_OK )
    return false;

  const char* pRes = Tcl_GetStringResult( this->interp()->GetTclInterp() );

  return pRes && *pRes;
}

//-----------------------------------------------------------------------------

void asiUI_ControlsPart::updateDxfAvailability()
{
  const bool isAvailable = this->hasCommand( DxfReadUiCommand() ) ||
                           this->hasCommand( DxfReadCommand() );

  const QString tip = isAvailable ? "Load the part from a DXF file"
                                  : "Available only in Extensions";

  m_widgets.Load.pDXF->setEnabled(isAvailable);
  //
  m_widgets.Load.pDXF->setToolTip(tip);
  m_widgets.Load.pDXFHost->setToolTip(tip);
}

//-----------------------------------------------------------------------------

void asiUI_ControlsPart::showEvent(QShowEvent* evt)
{
  QScrollArea::showEvent(evt);

  this->updateDxfAvailability();
}

//-----------------------------------------------------------------------------

//! On DXF loading.
void asiUI_ControlsPart::onLoadFromDXF()
{
  // Where the other loaders in this panel go through asiEngine_Part directly,
  // this one goes through the interpreter: the DXF reader is not part of the
  // open core, and a command name is the only thing that can be depended upon
  // here. The command itself actualizes the viewer and the object browser, so
  // there is nothing to emit afterwards.
  if ( this->hasCommand( DxfReadUiCommand() ) )
  {
    // The plugin owns the whole interaction, file selection included.
    this->interp()->Eval( TCollection_AsciiString( DxfReadUiCommand() ) );
    return;
  }

  if ( !this->hasCommand( DxfReadCommand() ) )
  {
    m_notifier.SendLogMessage( LogErr(Normal) << "The '%1' command is not available in this build."
                                              << DxfReadCommand() );
    return;
  }

  QString filename = asiUI_Common::selectFile("DXF (*.dxf)",
                                              "Select DXF file",
                                              "Save DXF file",
                                               asiUI_Common::OpenSaveAction_Open);
  //
  if ( filename.isEmpty() )
    return;

  m_notifier.SetMessageKey("Load DXF");

  // Braces suppress substitution altogether, so a path containing spaces,
  // brackets or a dollar sign reaches the command as a single, literal
  // argument. Backslashes become forward slashes first, since a Windows path
  // is otherwise a minefield of escapes.
  QString normalized = filename;
  normalized.replace('\\', '/');
  //
  TCollection_AsciiString cmd( DxfReadCommand() );
  cmd += " -filename {";
  cmd += QStr2AsciiStr(normalized);
  cmd += "}";

  if ( this->interp()->Eval(cmd) != TCL_OK )
  {
    // The command reports its own diagnostics through the same notifier, so
    // there is nothing to add here beyond the failure itself.
    m_notifier.SetProgressStatus(Progress_Failed);
    return;
  }

  m_notifier.SendLogMessage( LogNotice(Normal) << "Part loaded from DXF file '%1'."
                                               << QStr2AsciiStr(filename) );
  m_notifier.SetProgressStatus(Progress_Succeeded);
}

//-----------------------------------------------------------------------------

//! On BREP loading.
void asiUI_ControlsPart::onLoadFromBRep()
{
  QString filename = asiUI_Common::selectBRepFile(asiUI_Common::OpenSaveAction_Open);
  //
  if ( filename.isEmpty() )
    return;

  m_notifier.SetMessageKey("Load BREP");

  asiEngine_Part partApi(m_model);

  // Read BREP.
  m_model->OpenCommand();
  {
    if ( !partApi.Import( QStr2AsciiStr(filename) ) )
    {
      m_model->AbortCommand();

      m_notifier.SendLogMessage(LogErr(Normal) << "Cannot read BREP file.");
      m_notifier.SetProgressStatus(Progress_Failed);
      return;
    }
  }
  m_model->CommitCommand();
  //
  m_notifier.SendLogMessage( LogNotice(Normal) << "Part loaded from BREP file '%1'."
                                               << QStr2AsciiStr(filename) );
  m_notifier.SetProgressStatus(Progress_Succeeded);

  // Notify
  emit partLoaded(filename);
}

//-----------------------------------------------------------------------------

//! On IGES loading.
void asiUI_ControlsPart::onLoadFromIGES()
{
  QString filename = asiUI_Common::selectIGESFile(asiUI_Common::OpenSaveAction_Open);
  //
  if ( filename.isEmpty() )
    return;

  m_notifier.SetMessageKey("Load IGES");

  asiEngine_Part partApi(m_model);

  // Read IGES.
  m_model->OpenCommand();
  {
    if ( !partApi.Import( QStr2AsciiStr(filename) ) )
    {
      m_model->AbortCommand();

      m_notifier.SendLogMessage(LogErr(Normal) << "Cannot read IGES file.");
      m_notifier.SetProgressStatus(Progress_Failed);
      return;
    }
  }
  m_model->CommitCommand();
  //
  m_notifier.SendLogMessage( LogNotice(Normal) << "Part loaded from IGES file '%1'."
                                               << QStr2AsciiStr(filename) );
  m_notifier.SetProgressStatus(Progress_Succeeded);

  // Notify
  emit partLoaded(filename);
}

//-----------------------------------------------------------------------------

//! On BREP adding.
void asiUI_ControlsPart::onLoadFromBRepAppend()
{
  QStringList filenames = asiUI_Common::selectBRepFiles(); // Multiple selection.
  //
  if ( filenames.isEmpty() )
    return;

  m_notifier.SetMessageKey("Add BREP");
  m_notifier.Init(2);

  // Create a compound shape to hold all new shapes.
  TopoDS_Compound combinedNewShapes;
  BRep_Builder builder;
  builder.MakeCompound(combinedNewShapes);

  // Load each file separately and put it into a compound.
  bool allSuccess = true;
  //
  for ( const QString& filename : filenames )
  {
    TopoDS_Shape shape;
    //
    if ( !asiAlgo_Utils::ReadBRep(QStr2AsciiStr(filename), shape) )
    {
      m_notifier.SendLogMessage( LogErr(Normal) << "Cannot read BREP file '%1'." << QStr2AsciiStr(filename) );
      //
      allSuccess = false;
      continue;
    }

    m_notifier.SendLogMessage( LogNotice(Normal) << "Shape loaded from BREP file '%1'." << QStr2AsciiStr(filename) );
    //
    builder.Add(combinedNewShapes, shape);
  }

  if ( combinedNewShapes.IsNull() )
  {
    m_notifier.SetProgressStatus(Progress_Failed);
    return;
  }

  m_notifier.StepProgress(1);
  m_notifier.SetMessageKey("Update accelerating structures");

  // Get existing part shape
  TopoDS_Shape partShape = asiEngine_Part(m_model).GetShape();

  // Final shape to update the model with
  TopoDS_Shape updatedShape;
  //
  if ( !partShape.IsNull() )
  {
    TopoDS_Compound finalCompound;
    builder.MakeCompound(finalCompound);
    builder.Add(finalCompound, partShape);
    builder.Add(finalCompound, combinedNewShapes);

    updatedShape = finalCompound;
  }
  else
  {
    updatedShape = combinedNewShapes;
  }

  // Update the model.
  m_model->OpenCommand(); // tx start
  {
    asiEngine_Part(m_model).Update( updatedShape, nullptr, !m_model->GetPartNode()->IsKeepTessParams() );
  }
  m_model->CommitCommand(); // tx commit

  m_notifier.StepProgress(1);
  m_notifier.SetProgressStatus(allSuccess ? Progress_Succeeded : Progress_Failed);

  // Notify for all files.
  emit partsAdded(filenames);
}

//-----------------------------------------------------------------------------

//! Loads model from STEP file.
void asiUI_ControlsPart::onLoadFromSTEP()
{
  Handle(asiData_PartNode) geom_n = m_model->GetPartNode();

  // Dialog for reading STEP
  asiUI_DialogSTEP* pDlg = new asiUI_DialogSTEP(m_model,
                                                geom_n,
                                                asiUI_DialogSTEP::Mode_Read,
                                                m_notifier,
                                                m_plotter,
                                                this);
  pDlg->exec();

  if(pDlg->isProceed())
  {
    // Notify
    emit partLoaded(pDlg->Filename);
  }
}

//-----------------------------------------------------------------------------

//! Saves model to STEP file.
void asiUI_ControlsPart::onSaveToSTEP()
{
  Handle(asiData_PartNode) part_n;
  TopoDS_Shape             part;
  //
  if ( !asiUI_Common::PartShape(m_model, part_n, part) ) return;

  // Dialog for STEP save
  asiUI_DialogSTEP* pDlg = new asiUI_DialogSTEP(m_model,
                                                part_n,
                                                asiUI_DialogSTEP::Mode_Write,
                                                m_notifier,
                                                m_plotter,
                                                this);
  pDlg->show();

  // Notify
  emit partSaved();
}

//-----------------------------------------------------------------------------

//! Saves model to BREP file.
void asiUI_ControlsPart::onSaveToBRep()
{
  Handle(asiData_PartNode) part_n;
  TopoDS_Shape             part;
  //
  if ( !asiUI_Common::PartShape(m_model, part_n, part) ) return;
  //
  QString
    filename = asiUI_Common::selectBRepFile(asiUI_Common::OpenSaveAction_Save);
  //
  if ( filename.isEmpty() )
    return;

  // Save shape
  if ( !asiAlgo_Utils::WriteBRep( part, QStr2AsciiStr(filename) ) )
  {
    m_notifier.SendLogMessage(LogErr(Normal) << "Cannot save shape to BREP.");
    return;
  }

  // Notify
  emit partSaved();
}

//-----------------------------------------------------------------------------

//! Switches to selection by faces.
void asiUI_ControlsPart::onSelectFaces()
{
  Handle(asiData_PartNode) part_n;
  TopoDS_Shape             part;
  //
  if ( !asiUI_Common::PartShape(m_model, part_n, part) ) return;

  // Notify
  emit selectionFacesOn();
}

//-----------------------------------------------------------------------------

//! Switches to selection by edges.
void asiUI_ControlsPart::onSelectEdges()
{
  Handle(asiData_PartNode) part_n;
  TopoDS_Shape             part;
  //
  if ( !asiUI_Common::PartShape(m_model, part_n, part) ) return;

  // Notify
  emit selectionEdgesOn();
}

//-----------------------------------------------------------------------------

//! Switches to selection by vertices.
void asiUI_ControlsPart::onSelectVertices()
{
  Handle(asiData_PartNode) part_n;
  TopoDS_Shape             part;
  //
  if ( !asiUI_Common::PartShape(m_model, part_n, part) ) return;

  // Notify
  emit selectionVerticesOn();
}

//-----------------------------------------------------------------------------

//! Disables interactive selection.
void asiUI_ControlsPart::onSelectNone()
{
  // Notify
  emit selectionOff();
}
