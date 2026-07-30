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

#ifndef asiUI_XdePartsBrowser_h
#define asiUI_XdePartsBrowser_h

// asiUI includes
#include <asiUI_CommonFacilities.h>

// asiAsm includes
#include <asiAsm_XdeDoc.h>

// Qt includes
#pragma warning(push, 0)
#include <QTreeWidget>
#pragma warning(pop)

#pragma warning(disable : 4251)

//-----------------------------------------------------------------------------

// Qt role to store the part ID near the row.
#define PartsBrowserRolePartId Qt::UserRole

//-----------------------------------------------------------------------------

//! Flat list of the unique parts of an XDE document together with the number
//! of times each of them is used in the assembly.
//!
//! It is the same document seen from the other end than asiUI_XdeBrowser: the
//! tree answers "what is this occurrence", this one answers "how many of this
//! part are there". Hence a flat list and no hierarchy: a part is a prototype,
//! and prototypes do not nest.
class asiUI_EXPORT asiUI_XdePartsBrowser : public QTreeWidget
{
  Q_OBJECT

public:

  //! Creates a new instance of the parts list.
  //! \param[in] doc    XDE document to browse.
  //! \param[in] cf     common facilities.
  //! \param[in] parent parent widget (if any).
  asiUI_XdePartsBrowser(const Handle(asiAsm::xde::Doc)&       doc,
                        const Handle(asiUI_CommonFacilities)& cf,
                        QWidget*                              parent = nullptr);

  //! Dtor.
  virtual ~asiUI_XdePartsBrowser();

public:

  //! Populates the list from the document, preserving the current selection
  //! for the parts which are still there.
  void Populate();

  //! \param[out] parts IDs of the selected parts.
  void GetSelectedParts(asiAsm::xde::PartIds& parts) const;

  //! Selects the rows corresponding to the passed parts, dropping whatever was
  //! selected before.
  //!
  //! No selection signal is emitted: the caller is the one who asked for this
  //! selection, so echoing it back would only invite a feedback loop.
  //!
  //! \param[in] parts parts to select.
  void SetSelectedParts(const asiAsm::xde::PartIds& parts);

//-----------------------------------------------------------------------------
signals:

  //! Emitted when the user changes the selection in the list.
  void partsSelected();

//-----------------------------------------------------------------------------
protected slots:

  //! Reaction on selection in the list.
  void onSelectionChanged();

  //! Reaction on context menu opening.
  //! \param[in] pos position where the menu was requested.
  void onContextMenu(QPoint pos);

  //! Makes the selected part(s) the active part of the Data Model.
  void onSetActivePart();

protected:

  Handle(asiAsm::xde::Doc)       m_doc; //!< XDE document instance.
  Handle(asiUI_CommonFacilities) m_cf;  //!< Common UI facilities.

};

#pragma warning(default : 4251)

#endif
