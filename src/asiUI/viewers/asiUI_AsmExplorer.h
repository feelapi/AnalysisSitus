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

#ifndef asiUI_AsmExplorer_h
#define asiUI_AsmExplorer_h

// asiUI includes
#include <asiUI_ViewerAsm.h>
#include <asiUI_XdeBrowser.h>
#include <asiUI_XdePartsBrowser.h>

// Qt includes
#pragma warning(push, 0)
#include <QDockWidget>
#include <QMainWindow>
#include <QTabWidget>
#pragma warning(pop)

#pragma warning(disable : 4251)

//-----------------------------------------------------------------------------

//! Assembly explorer: the scene tree and the 3D view of one XDE document,
//! side by side, with their selections kept in sync.
//!
//! Selection synchronization is symmetric but not literal, because the two
//! sides address different things. The tree exposes the whole product
//! structure, including subassembly nodes which have no geometry of their own,
//! whereas the 3D scene contains leaf occurrences only. Selecting a
//! subassembly in the tree therefore selects its entire subtree in 3D, and a
//! multiple selection in the tree contributes the union of the subtrees.
//!
//! This is a QMainWindow so that the scene tree can live in a dock widget and
//! the visibility commands in a real toolbar.
class asiUI_EXPORT asiUI_AsmExplorer : public QMainWindow
{
  Q_OBJECT

public:

  //! Ctor.
  //! \param[in] doc    the XDE document to explore.
  //! \param[in] cf     the common facilities (used by the browser's context menu).
  //! \param[in] parent the parent widget.
  asiUI_AsmExplorer(const Handle(asiAsm::xde::Doc)&       doc,
                    const Handle(asiUI_CommonFacilities)& cf,
                    QWidget*                              parent = nullptr);

  //! Dtor.
  virtual ~asiUI_AsmExplorer();

public:

  //! \return the scene tree.
  asiUI_XdeBrowser* GetBrowser() const
  {
    return m_pBrowser;
  }

  //! \return the list of unique parts.
  asiUI_XdePartsBrowser* GetPartsBrowser() const
  {
    return m_pParts;
  }

  //! \return the 3D viewer.
  asiUI_ViewerAsm* GetViewer() const
  {
    return m_pViewer;
  }

  //! \return the dock hosting the scene tree.
  QDockWidget* GetBrowserDock() const
  {
    return m_pBrowserDock;
  }

protected slots:

  //! Reaction on selection in the scene tree: highlights the corresponding
  //! occurrences in 3D.
  void onTreeSelectionChanged();

  //! Reaction on selection in the 3D view: highlights the corresponding row
  //! in the scene tree and in the parts list.
  void onViewSelectionChanged();

  //! Reaction on selection in the parts list: highlights every occurrence of
  //! the selected parts in 3D.
  void onPartsSelectionChanged();

  //! Builds the context menu of the 3D view.
  //! \param[in] pos position of the request, in the viewer's coordinates.
  void onViewContextMenu(QPoint pos);

  //! Makes what is selected in the 3D view the active part of the Data Model.
  void onSetActivePartFromView();

  //! Toggles the visibility of the current selection. Bound to Space in both
  //! panes.
  void onToggleVisibility();

  //! Reaction on a change of the product structure (e.g. compounds expanded):
  //! rebuilds the 3D scene, which the change has invalidated.
  void onStructureChanged();

  //! Shows every occurrence of the assembly.
  void onShowAll();

  //! Hides every occurrence of the assembly.
  void onHideAll();

  //! Shows the current selection.
  void onShowSelected();

  //! Hides the current selection.
  void onHideSelected();

  //! Hides everything except the current selection.
  void onShowOnly();

  //! Fits the camera to whatever is currently displayed.
  void onFitAll();

  //! Removes the selected parts, with all their occurrences, from the
  //! document.
  void onDeleteParts();

  //! Finds the "junk" parts, i.e. the ones carrying no solid or surface
  //! geometry, and selects them.
  void onFindJunk();

  //! Turns the compound parts into subassemblies.
  void onExplodeCompounds();

protected:

  //! Resolves the occurrences the visibility commands act upon.
  //!
  //! The 3D selection is preferred because it can hold several occurrences,
  //! whereas the tree is single-selection. The tree is the fallback, and it is
  //! what makes the commands reversible: hiding an occurrence drops it from
  //! the 3D selection, but its row stays selected, so a subsequent "Show"
  //! still finds it. A selected subassembly row stands for its whole subtree.
  //!
  //! \param[out] items resolved occurrences.
  void collectTargetItems(asiAsm::xde::AssemblyItemIds& items) const;

  //! Expands the given rows to the occurrences the 3D scene actually holds.
  //!
  //! A row may be a subassembly, which has no presentation of its own, so each
  //! one contributes its subtree. The result is de-duplicated because selecting
  //! a subassembly together with one of its children would otherwise offer the
  //! same occurrence twice.
  //!
  //! \param[in]  rows  assembly items to expand.
  //! \param[out] items resulting occurrences.
  void toSceneItems(const asiAsm::xde::AssemblyItemIds& rows,
                    asiAsm::xde::AssemblyItemIds&       items) const;

  //! Resolves the parts the simplification commands act upon: the selection of
  //! the parts list if there is one, otherwise the parts behind whatever is
  //! selected in 3D or in the scene tree.
  //! \param[out] parts resolved parts.
  void collectTargetParts(asiAsm::xde::PartIds& parts) const;

  //! Rebuilds everything this window shows. The scene tree, the parts list and
  //! the 3D scene are all pure functions of the document, so once its product
  //! structure has changed there is nothing incremental to salvage in any of
  //! them.
  void rebuildAll();

  //! Shows or hides the occurrences resolved by collectTargetItems().
  //! \param[in] on true to show, false to hide.
  void setTargetsVisible(const bool on);

  //! Pushes the current visibility state of the scene into the tree, so that
  //! hidden occurrences read as greyed-out rows.
  void refreshHiddenState();

  Handle(asiAsm::xde::Doc)       m_doc;      //!< XDE document being explored.
  Handle(asiUI_CommonFacilities) m_cf;       //!< Common facilities.
  ActAPI_ProgressEntry           m_progress; //!< Progress notifier.

  asiUI_XdeBrowser*      m_pBrowser;     //!< Scene tree.
  asiUI_XdePartsBrowser* m_pParts;       //!< List of unique parts.
  QTabWidget*            m_pTabs;        //!< Tabs hosting the two lists.
  QDockWidget*           m_pBrowserDock; //!< Dock hosting the tabs.
  asiUI_ViewerAsm*       m_pViewer;      //!< 3D viewer.

  //! Guards against the ping-pong of the two selection reactions: setting the
  //! selection on one side emits the signal that would drive the other back.
  bool m_bSyncing;

};

#pragma warning(default : 4251)

#endif
