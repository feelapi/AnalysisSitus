//-----------------------------------------------------------------------------
// Created on: 25 November 2015
//-----------------------------------------------------------------------------
// Copyright (c) 2017, Sergey Slyadnev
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

#ifndef asiUI_ControlsPart_h
#define asiUI_ControlsPart_h

// asiUI includes
#include <asiUI_ViewerPart.h>

// asiTcl includes
#include <asiTcl_Interp.h>

// asiEngine includes
#include <asiEngine_Model.h>

// asiVisu includes
#include <asiVisu_PrsManager.h>

// Active Data includes
#include <ActAPI_IPlotter.h>
#include <ActAPI_IProgressNotifier.h>

// Qt includes
#pragma warning(push, 0)
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#pragma warning(pop)

//-----------------------------------------------------------------------------

//! Controls in 'Part' tab.
class asiUI_ControlsPart : public QScrollArea
{
  Q_OBJECT

public:

  //! Name of the command the DXF button falls back to. It reads a file and
  //! makes it the active part, and that is all the open core assumes about it.
  static const char* DxfReadCommand()
  {
    return "dxf-read";
  }

  //! Name of the command the DXF button prefers, if it is registered.
  //!
  //! This is the seam for the closed part of the product. The open core cannot
  //! carry the DXF logic, so it carries only these two *names*: whatever they
  //! do is registered by a plugin at runtime, and the plugin is free to open
  //! its own dialog, ask for tolerances, layers or anything else before doing
  //! the reading. Where the fallback command dictates the interaction (this
  //! panel picks the file and passes it in), this one owns the interaction
  //! entirely -- the panel just runs it.
  static const char* DxfReadUiCommand()
  {
    return "dxf-read-ui";
  }

public:

  //! Constructor.
  //! \param[in] model       Data Model instance.
  //! \param[in] pPartViewer Part viewer.
  //! \param[in] notifier    progress notifier.
  //! \param[in] plotter     imperative plotter.
  //! \param[in] parent      parent widget.
  asiUI_EXPORT
    asiUI_ControlsPart(const Handle(asiEngine_Model)& model,
                       asiUI_ViewerPart*              pPartViewer,
                       ActAPI_ProgressEntry           notifier,
                       ActAPI_PlotterEntry            plotter,
                       QWidget*                       parent = nullptr);

  //! Sets the Tcl interpreter to look the plugin commands up in.
  //!
  //! This is deliberately not a ctor argument: the interpreter is created
  //! after the dock widgets are, so at construction time there is nothing to
  //! pass. Call it once the interpreter exists; until then the panel simply
  //! reports that no command is available.
  //!
  //! \param[in] interp the interpreter to set.
  asiUI_EXPORT void
    SetInterp(const Handle(asiTcl_Interp)& interp);

public slots:

  /* Load */
  void onLoadFromSTEP       ();
  void onLoadFromBRep       ();
  void onLoadFromBRepAppend ();
  void onLoadFromIGES       ();
  void onLoadFromDXF        ();

  /* Save */
  void onSaveToSTEP();
  void onSaveToBRep();

  /* Visualization */
  void onSelectFaces    ();
  void onSelectEdges    ();
  void onSelectVertices ();
  void onSelectNone     ();

signals:

  void partLoaded          (const QString&);
  void partsAdded          (const QStringList&);
  void partSaved           ();
  void partModified        ();
  void selectionFacesOn    ();
  void selectionEdgesOn    ();
  void selectionVerticesOn ();
  void selectionOff        ();

protected:

  //! \return the Tcl interpreter, or a null handle if it does not exist yet.
  const Handle(asiTcl_Interp)& interp() const;

  //! Checks whether the interpreter knows the given command. Commands are
  //! brought in by whichever plugins happen to be loaded, so this is a runtime
  //! question and not a compile-time one.
  //! \param[in] cmd command name.
  //! \return true if the command is registered.
  bool hasCommand(const char* cmd) const;

  //! Enables or disables the DXF button depending on whether the commands
  //! behind it exist in this build.
  void updateDxfAvailability();

  //! Re-checks the DXF button whenever the panel becomes visible: the plugins
  //! are loaded after the dock widgets are built.
  virtual void showEvent(QShowEvent*) override;

private:

  QVBoxLayout* m_pMainLayout; //!< Layout of the widget.

  //! Widgets.
  struct t_widgets
  {
    struct t_load
    {
      t_load() : pSTEP(nullptr), pBRep(nullptr), pBRepAppend(nullptr),
                 pIGES(nullptr), pDXF(nullptr), pDXFHost(nullptr) {} //!< Ctor.

      QPushButton* pSTEP;       //!< Button for STEP loading.
      QPushButton* pBRep;       //!< Button for BREP loading.
      QPushButton* pBRepAppend; //!< Button for adding BREP.
      QPushButton* pIGES;       //!< Button for IGES loading.
      QPushButton* pDXF;        //!< Button for DXF loading (Extensions only).

      //! Carrier of the DXF button. Qt does not deliver mouse events to a
      //! disabled widget, so a disabled button never shows a tooltip of its
      //! own; the event reaches its enabled parent instead, which is what this
      //! wrapper exists to be.
      QWidget*     pDXFHost;
    } Load;

    struct t_save
    {
      t_save() : pSTEP(nullptr), pBRep(nullptr) {} //!< Ctor.

      QPushButton* pSTEP; //!< Save shape to STEP.
      QPushButton* pBRep; //!< Save shape to BREP.
    } Save;

    struct t_select
    {
      t_select() : pFaces(nullptr), pEdges(nullptr), pVertices(nullptr), pNone(nullptr) {} //!< Ctor.

      QPushButton* pFaces;    //!< Enables selection by faces.
      QPushButton* pEdges;    //!< Enables selection by edges.
      QPushButton* pVertices; //!< Enables selection by vertices.
      QPushButton* pNone;     //!< Disables interactive selection.
    } Select;
  };

  t_widgets               m_widgets;      //!< Involved widgets.
  Handle(asiTcl_Interp)   m_interp;       //!< Tcl interpreter (set after construction).
  Handle(asiEngine_Model) m_model;        //!< Data Model instance.
  asiUI_ViewerPart*       m_partViewer;   //!< Part viewer.
  ActAPI_ProgressEntry    m_notifier;     //!< Progress Notifier.
  ActAPI_PlotterEntry     m_plotter;      //!< Imperative Plotter.
  int                     m_iPrevSelMode; //!< Previous selection mode.

};

#endif
