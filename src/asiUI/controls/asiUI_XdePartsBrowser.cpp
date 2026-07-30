//-----------------------------------------------------------------------------
// Created on: 03 August 2026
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
#include <asiUI_XdePartsBrowser.h>

// asiUI includes
#include <asiUI_Common.h>
#include <asiUI_XdeUtils.h>

// OCCT includes
#include <BRep_Builder.hxx>
#include <NCollection_DataMap.hxx>
#include <TopoDS_Compound.hxx>

// Qt includes
#pragma warning(push, 0)
#include <QHeaderView>
#include <QMenu>
#pragma warning(pop)

using namespace asiAsm::xde;

//-----------------------------------------------------------------------------

namespace
{
  //! Columns of the list.
  enum PartsColumn
  {
    PartsColumn_Name = 0,
    PartsColumn_Quantity,
    PartsColumn_PersistentId,
    PartsColumn_LAST
  };
}

//-----------------------------------------------------------------------------

asiUI_XdePartsBrowser::asiUI_XdePartsBrowser(const Handle(Doc)&                    doc,
                                             const Handle(asiUI_CommonFacilities)& cf,
                                             QWidget*                              parent)
: QTreeWidget (parent),
  m_doc       (doc),
  m_cf        (cf)
{
  // Configure.
  this->setEditTriggers(QAbstractItemView::NoEditTriggers);
  this->setColumnCount(PartsColumn_LAST);
  this->setHeaderLabels( QStringList() << "Part" << "Quantity" << "Persistent ID" );

  // A part is a prototype, and prototypes do not nest: the expand/collapse
  // handles would be decoration over rows which never have children.
  this->setRootIsDecorated(false);

  // The list is built from a data map, whose order is a hash order, so the
  // rows are sorted rather than left in whatever sequence they arrived.
  this->setSortingEnabled(true);
  this->sortByColumn(PartsColumn_Name, Qt::AscendingOrder);

  // Configure selection. Several parts can be looked at together, matching
  // what the 3D view and the scene tree of the explorer allow.
  this->setSelectionMode(QAbstractItemView::ExtendedSelection);
  this->setSelectionBehavior(QAbstractItemView::SelectRows);

  // Reactions.
  connect( this, SIGNAL( itemSelectionChanged() ), this, SLOT( onSelectionChanged() ) );

  // Context menu.
  this->setContextMenuPolicy(Qt::CustomContextMenu);
  //
  connect( this, SIGNAL( customContextMenuRequested(QPoint) ),
           this, SLOT  ( onContextMenu(QPoint) ) );
}

//-----------------------------------------------------------------------------

asiUI_XdePartsBrowser::~asiUI_XdePartsBrowser()
{}

//-----------------------------------------------------------------------------

void asiUI_XdePartsBrowser::Populate()
{
  if ( m_doc.IsNull() )
  {
    if ( !m_cf.IsNull() )
      m_cf->Progress.SendLogMessage( LogErr(Normal) << "XDE document is not initialized." );

    return;
  }

  // Remember the selection so that a repopulation (e.g. after the compounds
  // have been expanded) does not silently drop it.
  PartIds selected;
  this->GetSelectedParts(selected);

  // Counting is delegated to the document: it builds the hierarchical assembly
  // graph and reads the usage occurrence quantity off it, which is a property
  // of the graph rather than something to be recomputed by walking the tree.
  NCollection_DataMap<PartId, int, PartId::Hasher> quantities;
  m_doc->CountParts(quantities);

  // Sorting is switched off while the rows are added: with it on, every single
  // insertion would re-sort the list.
  this->setSortingEnabled(false);
  //
  this->clear();

  static QIcon icoPart(":icons/asitus/asm_part_icon_16x16");

  for ( NCollection_DataMap<PartId, int, PartId::Hasher>::Iterator it(quantities);
        it.More(); it.Next() )
  {
    const PartId& pid = it.Key();

    // An unnamed part is shown by its entry: a blank row would be
    // indistinguishable from its neighbours.
    QString name = ExtStr2QStr( m_doc->GetPartName(pid) );
    //
    if ( name.isEmpty() )
      name = AsciiStr2QStr(pid.Entry);

    QTreeWidgetItem* itemUi = new QTreeWidgetItem;
    //
    itemUi->setText ( PartsColumn_Name, name );
    itemUi->setIcon ( PartsColumn_Name, icoPart );
    itemUi->setText ( PartsColumn_PersistentId, pid.Entry.ToCString() );
    itemUi->setFlags( Qt::ItemIsEnabled | Qt::ItemIsSelectable );
    itemUi->setData ( PartsColumn_Name, PartsBrowserRolePartId, AsciiStr2QStr(pid.Entry) );

    // The quantity is stored as a number and not as its text, so that ordering
    // by this column is numeric: as text, 10 would come before 2.
    itemUi->setData( PartsColumn_Quantity, Qt::DisplayRole, it.Value() );
    itemUi->setTextAlignment( PartsColumn_Quantity, Qt::AlignRight | Qt::AlignVCenter );

    this->addTopLevelItem(itemUi);
  }

  this->setSortingEnabled(true);

  for ( int col = 0; col < this->columnCount(); ++col )
    this->resizeColumnToContents(col);

  // Restore the selection. No signal comes out of this: the list is being
  // rebuilt, not chosen anew by the user.
  this->SetSelectedParts(selected);
}

//-----------------------------------------------------------------------------

void asiUI_XdePartsBrowser::GetSelectedParts(PartIds& parts) const
{
  const QList<QTreeWidgetItem*> items = this->selectedItems();
  //
  for ( QList<QTreeWidgetItem*>::const_iterator it = items.cbegin(); it != items.cend(); ++it )
  {
    const QString entry = (*it)->data(PartsColumn_Name, PartsBrowserRolePartId).toString();
    //
    if ( entry.isEmpty() )
      continue;

    parts.Append( PartId( QStr2AsciiStr(entry) ) );
  }
}

//-----------------------------------------------------------------------------

void asiUI_XdePartsBrowser::onContextMenu(QPoint pos)
{
  PartIds parts;
  this->GetSelectedParts(parts);
  //
  if ( parts.IsEmpty() )
    return;

  QMenu* menu = new QMenu(this);
  //
  menu->addAction( "Set as active part", this, SLOT( onSetActivePart() ) );
  menu->popup( this->mapToGlobal(pos) );
}

//-----------------------------------------------------------------------------

void asiUI_XdePartsBrowser::onSetActivePart()
{
  if ( m_doc.IsNull() )
    return;

  PartIds parts;
  this->GetSelectedParts(parts);
  //
  if ( parts.IsEmpty() )
    return;

  /* A single part goes in as it is, together with its naming. */

  if ( parts.Size() == 1 )
  {
    const PartId& part = parts.First();

    asiUI_XdeUtils::SetActivePart( m_cf, m_doc->GetShape(part), m_doc->GetNaming(part) );
    return;
  }

  /* Several parts are glued into a compound.

     Mind that this list shows prototypes, not occurrences, so there are no
     assembly placements to apply here: every prototype comes in its own local
     frame and the compound will normally have them all sitting on top of each
     other at the origin. That is the honest answer to "activate these parts",
     and the 3D view is where to pick them if their positions are what matters.
   */

  TopoDS_Compound comp;
  BRep_Builder    bbuilder;
  bbuilder.MakeCompound(comp);
  //
  for ( PartIds::Iterator it(parts); it.More(); it.Next() )
  {
    const TopoDS_Shape shape = m_doc->GetShape( it.Value() );
    //
    if ( !shape.IsNull() )
      bbuilder.Add(comp, shape);
  }

  if ( !m_cf.IsNull() )
    m_cf->Progress.SendLogMessage( LogNotice(Normal) << "Activating %1 parts as a compound. "
                                                        "The prototypes are not placed, so they "
                                                        "may overlap."
                                                     << parts.Size() );

  asiUI_XdeUtils::SetActivePart(m_cf, comp, nullptr);
}

//-----------------------------------------------------------------------------

void asiUI_XdePartsBrowser::SetSelectedParts(const PartIds& parts)
{
  QSet<QString> wanted;
  //
  for ( PartIds::Iterator it(parts); it.More(); it.Next() )
    wanted.insert( AsciiStr2QStr(it.Value().Entry) );

  this->blockSignals(true);
  {
    this->clearSelection();

    QTreeWidgetItem* first = nullptr;
    //
    for ( int row = 0; row < this->topLevelItemCount(); ++row )
    {
      QTreeWidgetItem* itemUi = this->topLevelItem(row);
      //
      if ( !wanted.contains( itemUi->data(PartsColumn_Name, PartsBrowserRolePartId).toString() ) )
        continue;

      itemUi->setSelected(true);
      //
      if ( !first )
        first = itemUi;
    }

    if ( first )
      this->scrollToItem(first);
  }
  this->blockSignals(false);
}

//-----------------------------------------------------------------------------

void asiUI_XdePartsBrowser::onSelectionChanged()
{
  emit partsSelected();
}
