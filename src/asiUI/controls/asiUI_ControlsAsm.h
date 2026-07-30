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

#ifndef asiUI_ControlsAsm_h
#define asiUI_ControlsAsm_h

// asiUI includes
#include <asiUI_Common.h>
#include <asiUI_CommonFacilities.h>

// asiTcl includes
#include <asiTcl_Interp.h>

// Active Data includes
#include <ActAPI_IPlotter.h>
#include <ActAPI_IProgressNotifier.h>

// Qt includes
#pragma warning(push, 0)
#include <QComboBox>
#include <QPushButton>
#include <QScrollArea>
#include <QStringList>
#include <QToolButton>
#include <QVBoxLayout>
#pragma warning(pop)

#pragma warning(disable : 4251)

//-----------------------------------------------------------------------------

//! Widget for assembly controls.
//!
//! The button is a thin façade over the \c asm-xde-* Tcl commands, evaluated
//! through the interpreter rather than reimplemented here. That is deliberate:
//! the commands already exist and are exercised by scripts, and routing the UI
//! through them keeps a single XDE document, held in the interpreter's variable
//! table, reachable from both the console and the panel. The alternative --
//! owning a document in the widget -- would give the UI and the console two
//! different assemblies with the same name.
//!
//! Which document the panel acts upon is visible rather than implied: the
//! commands address assemblies by variable name, the console may well have
//! loaded several, and the selector shows which of them the panel is aimed at.
//! The names it makes itself are \c M, \c M1, \c M2 and so on -- the first free
//! one is taken at every load, so loading twice never overwrites the assembly
//! that is already on screen.
class asiUI_EXPORT asiUI_ControlsAsm : public QScrollArea
{
  Q_OBJECT

public:

  //! \return name given to the first assembly the panel loads. The subsequent
  //!         ones are this name with an ordinal appended.
  static const char* DefaultModelName()
  {
    return "M";
  }

  //! The description reported by an XDE document variable. This is the
  //! contract asiTcl_Variable::WhatIs() exists to provide, and matching on it
  //! is what lets this widget recognize XDE documents without depending on
  //! cmdAsm, which sits above asiUI in the dependency order.
  static const char* XdeModelWhatIs()
  {
    return "XDE document";
  }

public:

  //! Ctor.
  //!
  //! The common facilities are held rather than the interpreter itself: the
  //! interpreter is created later than the dock widgets, so capturing it here
  //! would capture a null handle. It is read at the moment a command is run.
  //!
  //! \param[in] cf     common facilities.
  //! \param[in] parent parent widget.
  asiUI_ControlsAsm(const Handle(asiUI_CommonFacilities)& cf,
                    QWidget*                              parent = nullptr);

  //! Dtor.
  virtual ~asiUI_ControlsAsm();

public:

  //! \return name of the assembly the panel acts upon.
  TCollection_AsciiString GetModelName() const;

public slots:

  //! Re-reads the list of XDE documents known to the interpreter, preserving
  //! the current choice if it is still among them.
  void onRefreshModels();

  //! Loads an assembly from a STEP file and opens the assembly explorer on it.
  void onLoad();

  //! Saves the selected assembly to a STEP file.
  void onSaveSTEP();

  //! Opens the assembly explorer (scene tree plus 3D view) on the selected
  //! assembly.
  void onExplore();

protected:

  //! Evaluates a Tcl command, reporting a failure through the notifier.
  //! \param[in] cmd command to evaluate.
  //! \return true if the command succeeded.
  bool eval(const TCollection_AsciiString& cmd);

  //! Checks that the selected name denotes a loaded assembly, complaining if
  //! it does not.
  //! \return true if the assembly is available.
  bool checkLoaded();

  //! Collects the names of the interpreter variables which hold XDE documents.
  //! \param[out] names discovered names.
  void collectModelNames(QStringList& names) const;

  //! \return the first of 'M', 'M1', 'M2', ... which is not taken by an
  //!         interpreter variable yet.
  TCollection_AsciiString nextModelName() const;

  //! \return the Tcl interpreter, or a null handle if it does not exist yet.
  const Handle(asiTcl_Interp)& interp() const;

  //! Refreshes the model list whenever the panel becomes visible, so that an
  //! assembly loaded from the console shows up without any explicit action.
  virtual void showEvent(QShowEvent*) override;

private:

  QVBoxLayout* m_pMainLayout; //!< Layout of the widget.

  //! Widgets.
  struct t_widgets
  {
    t_widgets() : pModel    (nullptr),
                  pExplore  (nullptr),
                  pLoad     (nullptr),
                  pSaveSTEP (nullptr)
    {}

    QComboBox*   pModel;    //!< Assembly the panel acts upon.
    QToolButton* pExplore;  //!< Open the assembly explorer.
    QPushButton* pLoad;     //!< Load an assembly from STEP.
    QPushButton* pSaveSTEP; //!< Save the assembly to STEP.
  } m_widgets;

  Handle(asiUI_CommonFacilities) m_cf;       //!< Common facilities.
  ActAPI_ProgressEntry           m_notifier; //!< Progress notifier.
  ActAPI_PlotterEntry            m_plotter;  //!< Imperative plotter.

};

#pragma warning(default : 4251)

#endif
