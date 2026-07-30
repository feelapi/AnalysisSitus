//-----------------------------------------------------------------------------
// Created on: 19 December 2020
//-----------------------------------------------------------------------------
// Copyright (c) 2020-present, Sergey Slyadnev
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

#ifndef asiUI_XdeBrowser_h
#define asiUI_XdeBrowser_h

// asiUI includes
#include <asiUI_CommonFacilities.h>

// asiAsm includes
#include <asiAsm_XdeGraph.h>

// Qt includes
#pragma warning(push, 0)
#include <QSet>
#include <QTreeWidget>
#pragma warning(pop)

#pragma warning(disable : 4251)

//-----------------------------------------------------------------------------

// Qt role to store node ID near the tree item.
#define BrowserRoleNodeId Qt::UserRole

//-----------------------------------------------------------------------------

//! Tree view for browsing XDE assembly structure.
class asiUI_EXPORT asiUI_XdeBrowser : public QTreeWidget
{
  Q_OBJECT

public:

  //! Creates a new instance of tree view.
  //! \param[in] model  XDE document to browse.
  //! \param[in] cf     common facilities.
  //! \param[in] parent parent widget (if any).
  asiUI_XdeBrowser(const Handle(asiAsm::xde::Doc)&       doc,
                   const Handle(asiUI_CommonFacilities)& cf,
                   QWidget*                              parent = nullptr);

  //! Dtor.
  virtual ~asiUI_XdeBrowser();

public:

  //! Populates tree view from the Data Model.
  void Populate();

  //! Searches for an item with the given index and set that item selected.
  //! \param[in] nodeId target Node ID.
  void SetSelectedAssemblyItemId(const asiAsm::xde::AssemblyItemId& nodeId);

  //! Returns selected item.
  //! \return selected assembly item ID.
  asiAsm::xde::AssemblyItemId GetSelectedAssemblyItemId() const;

  //! Returns all selected items. Unlike GetSelectedAssemblyItemId(), this one
  //! copes with a multiple selection.
  //! \param[out] items selected assembly item IDs.
  void GetSelectedAssemblyItemIds(asiAsm::xde::AssemblyItemIds& items) const;

  //! Selects the rows corresponding to the passed assembly items, dropping
  //! whatever was selected before. Ancestors of the matched rows are expanded
  //! so that the selection is visible.
  //!
  //! No selection signal is emitted: the caller is the one who asked for this
  //! selection, so echoing it back would only invite a feedback loop.
  //!
  //! \param[in] items assembly items to select.
  void SetSelectedAssemblyItemIds(const asiAsm::xde::AssemblyItemIds& items);

  //! \return ID of the selected node in the graph.
  int GetSelectedNodeId() const;

  //! Highlights all tree items whose persistent ID (column 1 text) matches
  //! the given query. Clears selection if the query is empty. Expands ancestors
  //! of each match so that the matching rows are visible, and scrolls to the
  //! first match.
  //! \param[in] persistentId persistent ID to match (e.g., "0:1:1:7").
  void HighlightByPersistentId(const QString& persistentId);

  //! Greys out the rows corresponding to the passed (hidden) occurrences, and
  //! restores the normal appearance of all the others.
  //!
  //! A row with children is greyed out when *all* of its children are, so a
  //! subassembly reads as hidden exactly when nothing under it is displayed.
  //!
  //! \param[in] hiddenItems occurrences which are currently not displayed.
  void SetHiddenItems(const asiAsm::xde::AssemblyItemIds& hiddenItems);

protected:

  //! Adds all child items under the given root.
  //! \param[in] rootId root item in a Data Model.
  //! \param[in] rootUi root item in a tree view.
  void addChildren(const int        rootId,
                   QTreeWidgetItem* rootUi);

  //! Computes the assembly item ID for the given tree item by walking up the
  //! parents (same logic as GetSelectedAssemblyItemId but for an arbitrary item).
  //! \param[in] item tree item to process.
  //! \return computed assembly item ID.
  asiAsm::xde::AssemblyItemId
    assemblyItemIdForItem(const QTreeWidgetItem* item) const;

  //! Checks whether the current selection contains at least one part whose
  //! B-Rep is a compound, i.e. whether "Expand compounds" would do anything.
  //! \return true if there is something to expand.
  bool hasCompoundsToExpand() const;

  //! Recursively applies the "hidden" appearance to the given row and its
  //! descendants.
  //! \param[in] item   row to process.
  //! \param[in] hidden string IDs of the hidden occurrences.
  //! \return true if the row ended up greyed out.
  bool applyHiddenState(QTreeWidgetItem*     item,
                        const QSet<QString>& hidden);

//-----------------------------------------------------------------------------
signals:

  void nodeSelected();

  //! Emitted after the product structure of the document has been modified,
  //! e.g. by expanding compounds. Any 3D scene built over this document is
  //! stale at this point and has to be rebuilt.
  void structureChanged();

//-----------------------------------------------------------------------------
protected slots:

  //! Reaction on selection in a tree view.
  void onSelectionChanged();

  //! Reaction on context menu opening.
  //! \param[in] pos position.
  void onContextMenu(QPoint pos);

  //! Copies the name of the selected tree object to clipboard.
  void onCopyName();

  //! Copies assembly item ID to clipboard.
  void onCopyAssemblyItemId();

  //! Prints available part representations.
  void onPrintPartRepresentations();

  //! Shows part in the part view.
  void onShowPart();

  //! Shows subassembly in the assembly view.
  void onShowSubassembly();

  //! Turns the compound parts of the current selection into subassemblies.
  void onExpandCompounds();

  //! Sets active part.
  void onSetActivePart();

  //! Live search: highlights tree items whose persistent ID equals the text.
  //! Empty text clears the selection.
  //! \param[in] text current search text.
  void onSearchChanged(const QString& text);

  //! Search commit (Enter pressed): logs assembly item IDs of currently
  //! selected items to the progress logger.
  void onSearchEntered();

  //! Search deactivated (text cleared or Escape pressed): clears selection.
  void onSearchDeactivated();

protected:

  Handle(asiAsm::xde::Doc)       m_doc;      //!< XDE document instance.
  Handle(asiAsm::xde::Graph)     m_asmGraph; //!< Assembly graph.
  Handle(asiUI_CommonFacilities) m_cf;       //!< Common UI facilities.

};

#pragma warning(default : 4251)

#endif
