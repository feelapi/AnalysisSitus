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

// Own include
#include <asiUI_XdeBrowser.h>

// asiAlgo includes
#include <asiAlgo_Timer.h>

// asiAsm includes
#include <asiAsm_XdePartRepr.h>

// asiEngine includes
#include <asiEngine_Part.h>

// asiUI includes
#include <asiUI_Common.h>
#include <asiUI_IV.h>
#include <asiUI_XdeUtils.h>

// OCCT includes
#include <TColStd_MapIteratorOfPackedMapOfInteger.hxx>
#include <TColStd_PackedMapOfInteger.hxx>

// Qt includes
#pragma warning(push, 0)
#include <QApplication>
#include <QBrush>
#include <QClipboard>
#include <QColor>
#include <QHeaderView>
#include <QMenu>
#include <QTreeWidgetItemIterator>
#pragma warning(pop)

#define TREEVIEW_MINSIZE 200

//-----------------------------------------------------------------------------

TCollection_AsciiString GetItemLabel(const int                         id,
                                     const Handle(asiAsm::xde::Graph)& asmGraph,
                                     const Handle(asiAsm::xde::Doc)&   asmModel)
{
  // Get name of the persistent object.
  TCollection_ExtendedString name;
  asmModel->GetObjectName(asmGraph->GetPersistentId(id), name);

  // Generate label.
  return TCollection_AsciiString(name);
}

//-----------------------------------------------------------------------------

QIcon
  GetItemIcon(const int                         id,
              const Handle(asiAsm::xde::Graph)& asmGraph)
{
  static QIcon icoRoot         (":icons/asitus/asm_root_icon_16x16");
  static QIcon icoSubassembly  (":icons/asitus/asm_subassembly_icon_16x16");
  static QIcon icoPartInstance (":icons/asitus/asm_part_instance_icon_16x16");
  static QIcon icoPart         (":icons/asitus/asm_part_icon_16x16");

  asiAsm::xde::Graph::NodeType nodeType = asmGraph->GetNodeType(id);

  if ( asmGraph->GetRoots().Contains(id) )
    return icoRoot;

  if ( nodeType == asiAsm::xde::Graph::NodeType_Subassembly )
    return icoSubassembly;

  if ( (nodeType == asiAsm::xde::Graph::NodeType_PartOccurrence) ||
       (nodeType == asiAsm::xde::Graph::NodeType_SubassemblyOccurrence) )
    return icoPartInstance;

  if ( nodeType == asiAsm::xde::Graph::NodeType_Part )
    return icoPart;

  return QIcon();
}

//-----------------------------------------------------------------------------

asiUI_XdeBrowser::asiUI_XdeBrowser(const Handle(asiAsm::xde::Doc)&       doc,
                                   const Handle(asiUI_CommonFacilities)& cf,
                                   QWidget*                              parent)
: QTreeWidget (parent),
  m_doc       (doc),
  m_cf        (cf)
{
  // Configure.
  this->setEditTriggers(QAbstractItemView::NoEditTriggers);
  this->setColumnCount(3);
  this->setAutoExpandDelay(0);
  this->setHeaderLabels( QStringList() << "Assembly item" << "Persistent ID" << "Serial ID" );

  // Configure selection.
  this->setSelectionMode(QAbstractItemView::SingleSelection);
  this->setSelectionBehavior(QAbstractItemView::SelectRows);

  // Reactions.
  connect( this, SIGNAL( itemSelectionChanged() ), this, SLOT( onSelectionChanged() ) );
  //
  this->setContextMenuPolicy(Qt::CustomContextMenu);
  //
  connect( this, SIGNAL( customContextMenuRequested(QPoint) ), this, SLOT( onContextMenu(QPoint) ) );
}

//-----------------------------------------------------------------------------

asiUI_XdeBrowser::~asiUI_XdeBrowser()
{}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::Populate()
{
  // Check XDE document.
  if ( m_doc.IsNull() )
  {
    m_cf->Progress.SendLogMessage( LogErr(Normal) << "XDE document is not initialized." );
    return;
  }

  // Remember which rows are expanded before anything is torn down. This has to
  // happen while the *old* graph is still in place, because reconstructing a
  // row's assembly item ID needs it. Rows are keyed by that ID rather than by
  // pointer or by graph node index, so the state survives a rebuild in which
  // the tree is repopulated from scratch.
  const bool    hadContent = ( this->topLevelItemCount() > 0 );
  QSet<QString> expandedIds;
  //
  if ( hadContent )
  {
    for ( QTreeWidgetItemIterator it(this); *it; ++it )
    {
      if ( (*it)->isExpanded() )
        expandedIds.insert( AsciiStr2QStr( this->assemblyItemIdForItem(*it).ToString() ) );
    }
  }

  // Prepare assembly graph.
  m_asmGraph = new asiAsm::xde::Graph(m_doc);

  // Clean up the existing contents.
  this->clear();

  // Add tree items.
  const TColStd_PackedMapOfInteger& roots = m_asmGraph->GetRoots();
  //
  for ( TColStd_MapIteratorOfPackedMapOfInteger rit(roots); rit.More(); rit.Next() )
  {
    const int rootId = rit.Key();
    //
    QTreeWidgetItem*
      rootUi = new QTreeWidgetItem( QStringList() << GetItemLabel(rootId,
                                                                  m_asmGraph,
                                                                  m_doc).ToCString() );
    //
    rootUi->setText  ( 1, m_asmGraph->GetPersistentId(rootId).ToCString() );
    rootUi->setText  ( 2, asiAlgo_Utils::Str::ToString<int>(rootId).c_str() );
    rootUi->setFlags ( Qt::ItemIsEnabled | Qt::ItemIsSelectable );
    rootUi->setData  ( 0, BrowserRoleNodeId, rootId );
    rootUi->setIcon  ( 0, GetItemIcon(rootId, m_asmGraph) );
    //
    this->addTopLevelItem(rootUi);
    this->addChildren(rootId, rootUi);
  }

  if ( hadContent )
  {
    // Restore the previous expansion state. The iterator walks in pre-order,
    // so a parent is always expanded before its children are visited, which is
    // what makes a single pass sufficient.
    for ( QTreeWidgetItemIterator it(this); *it; ++it )
    {
      if ( expandedIds.contains( AsciiStr2QStr( this->assemblyItemIdForItem(*it).ToString() ) ) )
        (*it)->setExpanded(true);
    }
  }
  else
  {
    // Nothing to restore: show the first level, so that the tree opens on
    // something more useful than a single collapsed root.
    this->expandToDepth(0);
  }

  // Size the columns to their contents, so that the names are readable without
  // dragging the header about. Done after the expansion state is settled, so
  // that the widths account for the rows which are actually on screen.
  //
  // What is deliberately *not* done here is resizing the widget itself. This
  // tree lives inside a layout, which owns its geometry; adjusting its size
  // here shrank it to the extent of however many rows happened to be expanded,
  // which after a repopulation (root collapsed) is a single row -- leaving a
  // small box stranded in the corner of its pane.
  for ( int col = 0; col < this->columnCount(); ++col )
    this->resizeColumnToContents(col);
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::SetSelectedAssemblyItemId(const asiAsm::xde::AssemblyItemId& nodeId)
{
  asiAsm::xde::AssemblyItemIds items;
  //
  if ( !nodeId.IsNull() )
    items.Append(nodeId);

  this->SetSelectedAssemblyItemIds(items);
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::GetSelectedAssemblyItemIds(asiAsm::xde::AssemblyItemIds& items) const
{
  const QList<QTreeWidgetItem*> selected = this->selectedItems();
  //
  for ( QList<QTreeWidgetItem*>::const_iterator it = selected.begin(); it != selected.end(); ++it )
  {
    const asiAsm::xde::AssemblyItemId item = this->assemblyItemIdForItem(*it);
    //
    if ( !item.IsNull() )
      items.Append(item);
  }
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::SetSelectedAssemblyItemIds(const asiAsm::xde::AssemblyItemIds& items)
{
  // Setting the selection row by row would emit itemSelectionChanged() on
  // every step. Signals are muted for the whole update instead: the caller
  // requested this selection, so it does not need to be told about it.
  const bool wasBlocked = this->blockSignals(true);
  {
    this->clearSelection();

    if ( !items.IsEmpty() )
    {
      // The tree is not indexed by assembly item ID, so the rows are matched
      // by reconstructing the ID of each one. The reconstruction is the same
      // one used for reporting the selection, hence the two directions cannot
      // drift apart. Lookup goes through a string set to keep this linear in
      // the number of rows rather than quadratic.
      QSet<QString> wanted;
      //
      for ( asiAsm::xde::AssemblyItemIds::Iterator it(items); it.More(); it.Next() )
        wanted.insert( AsciiStr2QStr( it.Value().ToString() ) );

      QTreeWidgetItem* firstMatch = nullptr;
      //
      for ( QTreeWidgetItemIterator it(this); *it; ++it )
      {
        if ( !wanted.contains( AsciiStr2QStr( this->assemblyItemIdForItem(*it).ToString() ) ) )
          continue;

        // Expand ancestors so that the row is reachable.
        for ( QTreeWidgetItem* parent = (*it)->parent(); parent; parent = parent->parent() )
          parent->setExpanded(true);

        (*it)->setSelected(true);

        if ( !firstMatch )
          firstMatch = *it;
      }

      if ( firstMatch )
        this->scrollToItem(firstMatch);
    }
  }
  this->blockSignals(wasBlocked);
}

//-----------------------------------------------------------------------------

asiAsm::xde::AssemblyItemId asiUI_XdeBrowser::GetSelectedAssemblyItemId() const
{
  QList<QTreeWidgetItem*> items = this->selectedItems();
  if ( !items.length() || items.length() > 1 )
    return asiAsm::xde::AssemblyItemId();

  return this->assemblyItemIdForItem( items.at(0) );
}

//-----------------------------------------------------------------------------

asiAsm::xde::AssemblyItemId
  asiUI_XdeBrowser::assemblyItemIdForItem(const QTreeWidgetItem* item) const
{
  if ( !item )
    return asiAsm::xde::AssemblyItemId();

  // Loop over the parents to gather all persistent IDs.
  asiAsm::xde::AssemblyItemId result;
  const QTreeWidgetItem*      cur = item;
  //
  do
  {
    // Get ID and type of the node in the assembly graph.
    const int                    nid  = cur->data(0, BrowserRoleNodeId).toInt();
    asiAsm::xde::Graph::NodeType type = m_asmGraph->GetNodeType(nid);

    // The assembly item ID does not contain prototypes' IDs except
    // the root one by convention.
    if ( ( (type != asiAsm::xde::Graph::NodeType_Part) &&
           (type != asiAsm::xde::Graph::NodeType_Subassembly) ) || !cur->parent() )
    {
      result.Prepend( QStr2AsciiStr( cur->text(1) ) );
    }

    // Go upper in the hierarchy.
    cur = cur->parent();
  }
  while ( cur );

  // Return the collected path as an assembly item ID.
  return result;
}

//-----------------------------------------------------------------------------

int asiUI_XdeBrowser::GetSelectedNodeId() const
{
  QList<QTreeWidgetItem*> items = this->selectedItems();
  if ( !items.length() || items.length() > 1 )
    return 0;

  QTreeWidgetItem* item = items.at(0);

  return item->data(0, BrowserRoleNodeId).toInt();
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::addChildren(const int        rootId,
                                   QTreeWidgetItem* rootUi)
{
  if ( !m_asmGraph->HasChildren(rootId) )
    return;

  // Add child tree items.
  const TColStd_PackedMapOfInteger& children = m_asmGraph->GetChildren(rootId);
  //
  for ( TColStd_MapIteratorOfPackedMapOfInteger cit(children); cit.More(); cit.Next() )
  {
    const int childId = cit.Key();
    //
    QTreeWidgetItem*
      childUi = new QTreeWidgetItem( QStringList() << GetItemLabel(childId,
                                                                   m_asmGraph,
                                                                   m_doc).ToCString() );
    //
    childUi->setText  ( 1, m_asmGraph->GetPersistentId(childId).ToCString() );
    childUi->setText  ( 2, asiAlgo_Utils::Str::ToString<int>(childId).c_str() );
    childUi->setFlags ( Qt::ItemIsEnabled | Qt::ItemIsSelectable );
    childUi->setData  ( 0, BrowserRoleNodeId, childId );
    childUi->setIcon  ( 0, GetItemIcon(childId, m_asmGraph) );
    //
    rootUi->addChild(childUi);

    // Repeat recursively.
    this->addChildren(childId, childUi);
  }
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::onSelectionChanged()
{
  emit nodeSelected();
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::onContextMenu(QPoint pos)
{
  QMenu* menu = new QMenu(this);

  // Get ID of the corresponding graph node.
  const int nid = this->GetSelectedNodeId();

  // Complete context menu.
  // ...

  menu->addAction( "Copy name",             this, SLOT( onCopyName() ) );
  menu->addAction( "Copy assembly item ID", this, SLOT( onCopyAssemblyItemId() ) );

  if ( nid )
  {
    if ( m_asmGraph->GetNodeType(nid) == asiAsm::xde::Graph::NodeType_Part )
    {
      menu->addAction( "Print representations", this, SLOT( onPrintPartRepresentations() ) );
      menu->addAction( "Show part",             this, SLOT( onShowPart() ) );
      menu->addAction( "Set as active part",    this, SLOT( onSetActivePart() ) );
    }

    menu->addAction( "Show (sub)assembly", this, SLOT( onShowSubassembly() ) );

    // Offered only when there is actually something to expand, so that the
    // command is never a silent no-op.
    if ( this->hasCompoundsToExpand() )
      menu->addAction( "Expand compounds", this, SLOT( onExpandCompounds() ) );
  }

  menu->popup( this->mapToGlobal(pos) );
}

//-----------------------------------------------------------------------------

bool asiUI_XdeBrowser::hasCompoundsToExpand() const
{
  // A subassembly is a legitimate starting point: what gets expanded is the
  // compound parts underneath it, so the leaves are what has to be inspected.
  asiAsm::xde::AssemblyItemIds seed, leaves;
  this->GetSelectedAssemblyItemIds(seed);
  //
  if ( seed.IsEmpty() )
    return false;
  //
  m_doc->GetLeafAssemblyItems(seed, leaves);

  for ( asiAsm::xde::AssemblyItemIds::Iterator it(leaves); it.More(); it.Next() )
  {
    const TopoDS_Shape shape = m_doc->GetShape( it.Value() );

    if ( !shape.IsNull() && ( shape.ShapeType() == TopAbs_COMPOUND ) )
      return true;
  }

  return false;
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::onExpandCompounds()
{
  // ExpandCompounds() expects the parts to start from, not the subassembly
  // that contains them; this mirrors what the `asm-xde-xcompounds` command
  // does with its `-items` argument.
  asiAsm::xde::AssemblyItemIds seed, leaves;
  this->GetSelectedAssemblyItemIds(seed);
  //
  if ( seed.IsEmpty() )
    return;
  //
  m_doc->GetLeafAssemblyItems(seed, leaves);

  TIMER_NEW
  TIMER_GO

  m_doc->ExpandCompounds(leaves);

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(m_cf->Progress, "Expand compounds")

  // The product structure has changed, so the tree no longer describes the
  // document and has to be rebuilt from scratch. Whoever owns a 3D scene over
  // this document has to rebuild it too, hence the signal.
  this->Populate();

  emit structureChanged();
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::onCopyName()
{
  QList<QTreeWidgetItem*> items = this->selectedItems();
  if ( !items.length() || items.length() > 1 )
    return;

  QTreeWidgetItem* item = items.at(0);

  // Set to clipboard.
  QClipboard* clipboard = QApplication::clipboard();
  clipboard->setText( item->text(0) );
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::onCopyAssemblyItemId()
{
  // Get the selected assembly item ID.
  asiAsm::xde::AssemblyItemId aiid = this->GetSelectedAssemblyItemId();

  // Set to clipboard.
  QClipboard* clipboard = QApplication::clipboard();
  clipboard->setText( AsciiStr2QStr( aiid.ToString() ) );

  // Notify.
  m_cf->Progress.SendLogMessage( LogInfo(Normal) << "Selected assembly item ID: %1"
                                                 << aiid.ToString() );
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::onPrintPartRepresentations()
{
  // Get the selected node ID.
  const int nid = this->GetSelectedNodeId();

  // Get the corresponding part ID.
  asiAsm::xde::PartId partId = m_asmGraph->GetPersistentId(nid);

  // Get available representations.
  std::vector<Handle(asiAsm::xde::PartRepr)> reps;
  //
  m_doc->GetPartRepresentations(partId, reps);

  // Notify.
  for ( auto rep : reps )
  {
    m_cf->Progress.SendLogMessage( LogInfo(Normal) << "\tNext available representation for [%1]: %2"
                                                   << partId.Entry.ToCString()
                                                   << rep->ToString() );
  }
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::onShowPart()
{
  // Get the selected node ID.
  const int nid = this->GetSelectedNodeId();

  // Get the corresponding part ID.
  asiAsm::xde::PartId partId = m_asmGraph->GetPersistentId(nid);

  // Get boundary representation.
  Handle(asiAsm::xde::PartBoundaryRepr) rep;
  //
  if ( !m_doc->GetPartRepresentation(partId, asiAsm::xde::PartBoundaryRepr::GUID(), rep) )
  {
    m_cf->Progress.SendLogMessage(LogErr(Normal) << "The part %1 does not have a boundary representation.");
    return;
  }


  TIMER_NEW
  TIMER_GO

  TCollection_AsciiString ivName("part "); ivName += partId.Entry;
  //
  m_cf->Plotter.REDRAW_SHAPE( ivName, rep->GetShape() );

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(m_cf->Progress, "Show (sub)assembly")
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::onShowSubassembly()
{
  // Get the selected node ID.
  const asiAsm::xde::AssemblyItemId& parentId = this->GetSelectedAssemblyItemId();

  TIMER_NEW
  TIMER_GO

  // Get leafs.
  Handle(asiAsm::xde::HAssemblyItemIdsMap)
    leafs = new asiAsm::xde::HAssemblyItemIdsMap;
  //
  m_doc->GetLeafAssemblyItems(parentId, leafs);

  // Draw each item individually.
  for ( asiAsm::xde::HAssemblyItemIdsMap::Iterator it(*leafs); it.More(); it.Next() )
  {
    const asiAsm::xde::AssemblyItemId& aiid = it.Value();

    // Get part.
    asiAsm::xde::PartId part;
    m_doc->GetAsPartId(aiid, part);

    // Get color.
    Quantity_Color color;
    if ( !m_doc->GetColor(part, color) )
      color = Quantity_NOC_GREEN;

    // Draw subassembly
    TCollection_AsciiString ivName("assembly-item-"); ivName += aiid.ToString();
    //
    m_cf->Plotter.REDRAW_SHAPE( ivName, m_doc->GetShape(aiid),
                                ActAPI_Color(color.Red(), color.Green(), color.Blue(), Quantity_TOC_RGB) );

  }

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER(m_cf->Progress, "Show (sub)assembly")
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::onSetActivePart()
{
  // Get the selected node ID.
  const int nid = this->GetSelectedNodeId();

  // Get the corresponding part ID.
  asiAsm::xde::PartId partId = m_asmGraph->GetPersistentId(nid);

  // Get boundary representation.
  Handle(asiAsm::xde::PartBoundaryRepr) rep;
  //
  if ( !m_doc->GetPartRepresentation(partId, asiAsm::xde::PartBoundaryRepr::GUID(), rep) )
  {
    m_cf->Progress.SendLogMessage(LogErr(Normal) << "The part %1 does not have a boundary representation.");
    return;
  }

  // Extract naming (if any). A tree node addresses the prototype rather than
  // any of its occurrences, so the shape is unlocated and the names still
  // refer to the very subshapes they were recorded against.
  Handle(asiAlgo_Naming) naming = m_doc->GetNaming(partId);

  asiUI_XdeUtils::SetActivePart(m_cf, rep->GetShape(), naming);
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::SetHiddenItems(const asiAsm::xde::AssemblyItemIds& hiddenItems)
{
  // Lookup by string keeps this independent of the OCCT hashers and makes the
  // per-row test a hash probe rather than a scan.
  QSet<QString> hidden;
  //
  for ( asiAsm::xde::AssemblyItemIds::Iterator it(hiddenItems); it.More(); it.Next() )
    hidden.insert( AsciiStr2QStr( it.Value().ToString() ) );

  for ( int i = 0; i < this->topLevelItemCount(); ++i )
    this->applyHiddenState(this->topLevelItem(i), hidden);
}

//-----------------------------------------------------------------------------

bool asiUI_XdeBrowser::applyHiddenState(QTreeWidgetItem*     item,
                                        const QSet<QString>& hidden)
{
  bool isGreyed;

  if ( item->childCount() == 0 )
  {
    isGreyed = hidden.contains( AsciiStr2QStr( this->assemblyItemIdForItem(item).ToString() ) );
  }
  else
  {
    // Every child has to be visited to get its own appearance right, so the
    // conjunction is accumulated rather than short-circuited.
    isGreyed = true;
    //
    for ( int i = 0; i < item->childCount(); ++i )
    {
      const bool isChildGreyed = this->applyHiddenState(item->child(i), hidden);
      //
      isGreyed = isGreyed && isChildGreyed;
    }
  }

  for ( int col = 0; col < this->columnCount(); ++col )
  {
    if ( isGreyed )
      item->setForeground( col, QBrush( QColor(128, 128, 128) ) );
    else
      item->setData(col, Qt::ForegroundRole, QVariant()); // Back to the stylesheet default.
  }

  return isGreyed;
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::HighlightByPersistentId(const QString& persistentId)
{
  this->clearSelection();

  if ( persistentId.isEmpty() )
    return;

  QTreeWidgetItem* firstMatch = nullptr;

  for ( QTreeWidgetItemIterator it(this); *it; ++it )
  {
    if ( (*it)->text(1) == persistentId )
    {
      (*it)->setSelected(true);

      // Expand ancestors so the match is visible.
      QTreeWidgetItem* parent = (*it)->parent();
      while ( parent )
      {
        parent->setExpanded(true);
        parent = parent->parent();
      }

      if ( !firstMatch )
        firstMatch = *it;
    }
  }

  if ( firstMatch )
    this->scrollToItem(firstMatch);
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::onSearchChanged(const QString& text)
{
  this->HighlightByPersistentId(text);
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::onSearchEntered()
{
  const QList<QTreeWidgetItem*> items = this->selectedItems();

  if ( items.isEmpty() )
  {
    m_cf->Progress.SendLogMessage(LogNotice(Normal)
      << "No tree items match the search query.");
    return;
  }

  m_cf->Progress.SendLogMessage(LogInfo(Normal)
    << "Found %1 match(es) for the persistent ID; assembly item IDs:"
    << (int) items.length());

  for ( int i = 0; i < items.length(); ++i )
  {
    const asiAsm::xde::AssemblyItemId aiid = this->assemblyItemIdForItem( items.at(i) );

    m_cf->Progress.SendLogMessage(LogInfo(Normal) << "  %1" << aiid.ToString());
  }
}

//-----------------------------------------------------------------------------

void asiUI_XdeBrowser::onSearchDeactivated()
{
  this->HighlightByPersistentId(QString());
}
