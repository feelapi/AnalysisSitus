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

#ifndef asiVisuAsm_Scene_h
#define asiVisuAsm_Scene_h

// asiVisuAsm includes
#include <asiVisuAsm_Instance.h>
#include <asiVisuAsm_PartPrs.h>

// asiAsm includes
#include <asiAsm_XdeDoc.h>

// Active Data includes
#include <ActAPI_IProgressNotifier.h>

// OCCT includes
#include <AIS_InteractiveContext.hxx>
#include <AIS_Shape.hxx>
#include <Bnd_Box.hxx>
#include <NCollection_DataMap.hxx>
#include <NCollection_IndexedDataMap.hxx>
#include <TDF_LabelMapHasher.hxx>

//-----------------------------------------------------------------------------

//! \ingroup ASIVISUASM
//!
//! The AIS scene built for an XDE document.
//!
//! This is the single entry point of the module. It walks the assembly, keeps
//! the prototype presentations cached, and maintains the map of displayed
//! occurrences so that any of them can be addressed later by its assembly
//! item ID.
//!
//! Typical use:
//! \code
//!   Handle(asiVisuAsm_Scene) scene = new asiVisuAsm_Scene(doc, context);
//!   scene->Build();
//!   ...
//!   asiAsm::xde::AssemblyItemIds selected;
//!   scene->GetSelectedItems(selected);
//! \endcode
class asiVisuAsm_Scene : public Standard_Transient
{
public:

  // OCCT RTTI
  DEFINE_STANDARD_RTTI_INLINE(asiVisuAsm_Scene, Standard_Transient)

public:

  //! Ctor.
  //! \param[in] doc      XDE document to visualize.
  //! \param[in] ctx      AIS interactive context to populate.
  //! \param[in] progress progress notifier.
  asiVisuAsm_EXPORT
    asiVisuAsm_Scene(const Handle(asiAsm::xde::Doc)&       doc,
                     const Handle(AIS_InteractiveContext)& ctx,
                     ActAPI_ProgressEntry                  progress = nullptr);

// Scene construction:
public:

  //! Rebuilds the scene from scratch: erases whatever was displayed before and
  //! displays one connected interactive per leaf assembly item.
  //! \param[in] updateViewer whether to update the viewer.
  //! \return true in case of success, false -- otherwise.
  asiVisuAsm_EXPORT bool
    Build(const bool updateViewer = true);

  //! Removes all presentations of this scene from the interactive context and
  //! drops the prototype cache.
  //! \param[in] updateViewer whether to update the viewer.
  asiVisuAsm_EXPORT void
    Clear(const bool updateViewer = true);

// Accessors:
public:

  //! \return the visualized XDE document.
  const Handle(asiAsm::xde::Doc)& GetDoc() const
  {
    return m_doc;
  }

  //! \return the populated interactive context.
  const Handle(AIS_InteractiveContext)& GetContext() const
  {
    return m_ctx;
  }

  //! \return the number of distinct prototypes, i.e. the number of times the
  //!         geometry was actually tessellated.
  int GetNumPrototypes() const
  {
    return m_protos.Extent();
  }

  //! \return the number of displayed occurrences.
  int GetNumInstances() const
  {
    return m_instances.Extent();
  }

  //! Finds the presentation of the given occurrence.
  //! \param[in] item assembly item of interest.
  //! \return presentation or null if the item is not displayed.
  asiVisuAsm_EXPORT Handle(asiVisuAsm_Instance)
    FindInstance(const asiAsm::xde::AssemblyItemId& item) const;

  //! Collects all displayed assembly items.
  //! \param[out] items displayed items.
  asiVisuAsm_EXPORT void
    GetItems(asiAsm::xde::AssemblyItemIds& items) const;

  //! Collects the displayed items of the subtree rooted at the given item,
  //! including the item itself if it is displayed.
  //! \param[in]  root  root of the subtree.
  //! \param[out] items collected items.
  asiVisuAsm_EXPORT void
    GetSubtreeItems(const asiAsm::xde::AssemblyItemId& root,
                    asiAsm::xde::AssemblyItemIds&      items) const;

// Selection:
public:

  //! Collects the assembly items which are currently selected in the context.
  //! \param[out] items selected items.
  asiVisuAsm_EXPORT void
    GetSelectedItems(asiAsm::xde::AssemblyItemIds& items) const;

  //! Selects the presentations of the given assembly items, dropping whatever
  //! was selected before.
  //! \param[in] items        items to select.
  //! \param[in] updateViewer whether to update the viewer.
  asiVisuAsm_EXPORT void
    SetSelectedItems(const asiAsm::xde::AssemblyItemIds& items,
                     const bool                          updateViewer = true);

  //! Rebuilds the bounding box shown around the current selection. Call it
  //! whenever the selection has been changed behind the back of this class,
  //! e.g. by picking in the view.
  //! \param[in] updateViewer whether to update the viewer.
  asiVisuAsm_EXPORT void
    UpdateSelectionBox(const bool updateViewer = true);

// Per-occurrence appearance:
public:

  //! Shows or hides an occurrence.
  //!
  //! Visibility *is* a per-occurrence property: erasing an instance removes
  //! its own (primitive-free) presentation from the view and leaves its
  //! siblings displayed.
  //!
  //! \param[in] item         item to process.
  //! \param[in] on           true to show, false to hide.
  //! \param[in] subtree      whether to process the whole subtree.
  //! \param[in] updateViewer whether to update the viewer.
  asiVisuAsm_EXPORT void
    SetVisible(const asiAsm::xde::AssemblyItemId& item,
               const bool                         on,
               const bool                         subtree      = true,
               const bool                         updateViewer = true);

  //! Shows or hides everything.
  //! \param[in] on           true to show, false to hide.
  //! \param[in] updateViewer whether to update the viewer.
  asiVisuAsm_EXPORT void
    SetVisibleAll(const bool on,
                  const bool updateViewer = true);

  //! Checks whether the presentation of the given occurrence is currently
  //! displayed. An occurrence which is not in the scene at all counts as
  //! not visible.
  //! \param[in] item item to check.
  //! \return true if the occurrence is displayed.
  asiVisuAsm_EXPORT bool
    IsVisible(const asiAsm::xde::AssemblyItemId& item) const;

// Per-prototype appearance:
public:

  //! Sets the color of the *part* referenced by the given occurrence.
  //!
  //! \warning This is deliberately not a per-occurrence operation, and the
  //!          naming reflects that. An instance presentation is connected to
  //!          the prototype's presentation with Graphic3d_TOC_DESCENDANT
  //!          (see PrsMgr_PresentationManager::Connect): it carries a
  //!          transformation but no primitives of its own, so the color lives
  //!          in the prototype's graphic groups and is shared by every
  //!          occurrence of that part. Setting a color on the instance would
  //!          silently do nothing. Per-occurrence coloring requires either a
  //!          dedicated (non-shared) presentation for the occurrence, which
  //!          defeats the instancing, or OCCT-level instanced rendering.
  //!
  //! \param[in] item         occurrence identifying the prototype to color.
  //! \param[in] color        color to set.
  //! \param[in] updateViewer whether to update the viewer.
  asiVisuAsm_EXPORT void
    SetPartColor(const asiAsm::xde::AssemblyItemId& item,
                 const Quantity_Color&              color,
                 const bool                         updateViewer = true);

  //! Sets the transparency of the *part* referenced by the given occurrence.
  //! The same sharing caveat as for SetPartColor() applies.
  //! \param[in] item         occurrence identifying the prototype.
  //! \param[in] value        transparency in range [0,1].
  //! \param[in] updateViewer whether to update the viewer.
  asiVisuAsm_EXPORT void
    SetPartTransparency(const asiAsm::xde::AssemblyItemId& item,
                        const double                       value,
                        const bool                         updateViewer = true);

protected:

  //! Returns the prototype presentation for the given label, building it on
  //! the first request and reusing it afterwards.
  //! \param[in] protoLabel label of the prototype.
  //! \return presentation or null if the prototype carries no valid shape.
  asiVisuAsm_EXPORT Handle(asiVisuAsm_PartPrs)
    getOrCreatePrototype(const TDF_Label& protoLabel);

  //! Collects the instances addressed by the given item (optionally with its
  //! subtree).
  //! \param[in]  item      item to resolve.
  //! \param[in]  subtree   whether to include the subtree.
  //! \param[out] instances resolved presentations.
  asiVisuAsm_EXPORT void
    resolve(const asiAsm::xde::AssemblyItemId&                  item,
            const bool                                          subtree,
            NCollection_List<Handle(asiVisuAsm_Instance)>&      instances) const;

  //! Pushes an appearance change made on a prototype through all occurrences
  //! referencing it. Required because the prototype itself is never displayed,
  //! hence never recomputed by the context on its own.
  //! \param[in] proto prototype presentation which has changed.
  asiVisuAsm_EXPORT void
    recomputePrototype(const Handle(asiVisuAsm_PartPrs)& proto);

protected:

  //! Prototype presentations, one per distinct part.
  typedef NCollection_DataMap<TDF_Label,
                              Handle(asiVisuAsm_PartPrs),
                              TDF_LabelMapHasher> t_protoMap;

  //! Occurrence presentations, keyed by assembly item ID.
  typedef NCollection_IndexedDataMap<asiAsm::xde::AssemblyItemId,
                                     Handle(asiVisuAsm_Instance),
                                     asiAsm::xde::AssemblyItemId::Hasher> t_instanceMap;

  //! Cached bounding boxes of the prototypes, in their own frames.
  typedef NCollection_DataMap<TDF_Label, Bnd_Box, TDF_LabelMapHasher> t_protoBoxMap;

  Handle(asiAsm::xde::Doc)       m_doc;       //!< Visualized document.
  Handle(AIS_InteractiveContext) m_ctx;       //!< Interactive context.
  t_protoMap                     m_protos;    //!< Prototype cache.
  t_instanceMap                  m_instances; //!< Displayed occurrences.

  mutable t_protoBoxMap    m_protoBoxes; //!< Bounding boxes of the prototypes.
  Handle(AIS_Shape)        m_bboxPrs;    //!< Bounding box of the current selection.

  ActAPI_ProgressEntry m_progress; //!< Progress notifier.

};

#endif
