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

// Own include
#include <asiVisuAsm_Scene.h>

// OCCT includes
#include <AIS_DisplayMode.hxx>
#include <BRepBndLib.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <Standard_ErrorHandler.hxx>
#include <TopoDS_Iterator.hxx>
#include <XCAFDoc_ShapeTool.hxx>

using namespace asiAsm::xde;

//-----------------------------------------------------------------------------

namespace
{
  //! Default color for the parts having no color attribute in XDE.
  static const Quantity_NameOfColor DefaultPartColor = Quantity_NOC_ANTIQUEWHITE;

  //! Checks whether the passed shape contains anything renderable.
  bool IsEmptyShape(const TopoDS_Shape& shape)
  {
    if ( shape.IsNull() )
      return true;

    if ( shape.ShapeType() != TopAbs_COMPOUND )
      return false;

    // An empty compound is a valid but useless shape: OCCT would happily
    // build a presentation with no primitives for it.
    return !TopoDS_Iterator(shape).More();
  }
}

//-----------------------------------------------------------------------------

asiVisuAsm_Scene::asiVisuAsm_Scene(const Handle(Doc)&                    doc,
                                   const Handle(AIS_InteractiveContext)& ctx,
                                   ActAPI_ProgressEntry                  progress)
: Standard_Transient (),
  m_doc              (doc),
  m_ctx              (ctx),
  m_progress         (progress)
{}

//-----------------------------------------------------------------------------

bool asiVisuAsm_Scene::Build(const bool updateViewer)
{
  if ( m_doc.IsNull() )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "XDE document is null.");
    return false;
  }

  if ( m_ctx.IsNull() )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "Interactive context is null.");
    return false;
  }

  // Start from a clean slate: the scene is a pure function of the document.
  this->Clear(false);

  // Only the leaves carry geometry: assemblies are pure structure. Asking the
  // document for the leaves (rather than walking the tree here) guarantees
  // that the item IDs of this scene are exactly the ones used elsewhere in
  // asiAsm, e.g. by the XDE browser.
  AssemblyItemIds leaves;
  m_doc->GetLeafAssemblyItems(leaves);

  // Progress is measured in occurrences rather than in prototypes: the number
  // of occurrences is known up front, whereas how many of them will turn out
  // to need a fresh tessellation is not.
  m_progress.SetMessageKey("Visualize assembly");
  m_progress.Init( leaves.Length() );

  int numSkipped = 0;

  for ( AssemblyItemIds::Iterator it(leaves); it.More(); it.Next() )
  {
    if ( m_progress.IsCancelling() )
    {
      this->Clear(updateViewer);
      m_progress.SetProgressStatus(Progress_Canceled);
      return false;
    }

    // Stepping at the top of the body keeps the accounting correct in the
    // presence of the `continue`s below, at the cost of the bar reaching its
    // end as the last occurrence starts rather than as it finishes.
    m_progress.StepProgress(1);

    const AssemblyItemId& item = it.Value();

    // Resolve the prototype this occurrence refers to.
    const TDF_Label protoLabel = m_doc->GetOriginal(item);
    //
    if ( protoLabel.IsNull() )
    {
      ++numSkipped;
      continue;
    }

    // Get (or build once) the heavy presentation of the prototype.
    Handle(asiVisuAsm_PartPrs) proto = this->getOrCreatePrototype(protoLabel);
    //
    if ( proto.IsNull() )
    {
      ++numSkipped;
      continue;
    }

    // The occurrence is nothing but a reference plus a placement.
    const TopLoc_Location loc = m_doc->GetParentLocation(item) * m_doc->GetOwnLocation(item);

    Handle(asiVisuAsm_Instance)
      instance = new asiVisuAsm_Instance(item, protoLabel);
    //
    instance->Connect( proto, loc.Transformation() );

    try
    {
      OCC_CATCH_SIGNALS

      // Selection mode 0 makes the whole occurrence selectable. Sub-shape
      // modes can be activated later on demand by the client code.
      m_ctx->Display(instance, AIS_Shaded, 0, false);
    }
    catch ( ... )
    {
      m_progress.SendLogMessage( LogWarn(Normal) << "Cannot display assembly item %1."
                                                 << item.ToString() );
      m_ctx->Remove(instance, false);
      ++numSkipped;
      continue;
    }

    m_instances.Add(item, instance);
  }

  if ( numSkipped )
    m_progress.SendLogMessage( LogWarn(Normal) << "%1 assembly item(s) were skipped."
                                               << numSkipped );

  m_progress.SendLogMessage( LogInfo(Normal) << "Assembly scene: %1 occurrence(s), %2 prototype(s)."
                                             << m_instances.Extent()
                                             << m_protos.Extent() );

  m_progress.SetProgressStatus(Progress_Succeeded);

  if ( updateViewer )
    m_ctx->UpdateCurrentViewer();

  return true;
}

//-----------------------------------------------------------------------------

void asiVisuAsm_Scene::Clear(const bool updateViewer)
{
  if ( !m_ctx.IsNull() )
  {
    for ( int i = 1; i <= m_instances.Extent(); ++i )
      m_ctx->Remove(m_instances.FindFromIndex(i), false);

    if ( !m_bboxPrs.IsNull() )
      m_ctx->Remove(m_bboxPrs, false);
  }

  m_bboxPrs.Nullify();
  m_instances.Clear();
  m_protos.Clear();
  m_protoBoxes.Clear();

  if ( updateViewer && !m_ctx.IsNull() )
    m_ctx->UpdateCurrentViewer();
}

//-----------------------------------------------------------------------------

Handle(asiVisuAsm_PartPrs)
  asiVisuAsm_Scene::getOrCreatePrototype(const TDF_Label& protoLabel)
{
  // Already tessellated? Then this is where the instancing pays off.
  if ( const Handle(asiVisuAsm_PartPrs)* pPrs = m_protos.Seek(protoLabel) )
    return *pPrs;

  const TopoDS_Shape shape = m_doc->GetShapeTool()->GetShape(protoLabel);
  //
  if ( ::IsEmptyShape(shape) )
    return nullptr;

  Handle(asiVisuAsm_PartPrs) prs = new asiVisuAsm_PartPrs(shape, protoLabel);

  // Apply the XDE color of the prototype, if any. This is the only place a
  // color can be applied: the instances carry no primitives of their own
  // (see the note on SetPartColor()), so color is a per-part property here.
  Quantity_ColorRGBA color;
  //
  if ( m_doc->GetColor(protoLabel, color) )
  {
    prs->SetColor( color.GetRGB() );

    const double transparency = 1.0 - color.Alpha();
    //
    if ( transparency > Precision::Confusion() )
      prs->SetTransparency(transparency);
  }
  else
  {
    prs->SetColor(DefaultPartColor);
  }

  m_protos.Bind(protoLabel, prs);
  return prs;
}

//-----------------------------------------------------------------------------

Handle(asiVisuAsm_Instance)
  asiVisuAsm_Scene::FindInstance(const AssemblyItemId& item) const
{
  if ( const Handle(asiVisuAsm_Instance)* pInst = m_instances.Seek(item) )
    return *pInst;

  return nullptr;
}

//-----------------------------------------------------------------------------

void asiVisuAsm_Scene::GetItems(AssemblyItemIds& items) const
{
  for ( int i = 1; i <= m_instances.Extent(); ++i )
    items.Append( m_instances.FindKey(i) );
}

//-----------------------------------------------------------------------------

void asiVisuAsm_Scene::GetSubtreeItems(const AssemblyItemId& root,
                                       AssemblyItemIds&      items) const
{
  for ( int i = 1; i <= m_instances.Extent(); ++i )
  {
    const AssemblyItemId& item = m_instances.FindKey(i);

    if ( item.IsEqual(root) || item.IsChild(root) )
      items.Append(item);
  }
}

//-----------------------------------------------------------------------------

void asiVisuAsm_Scene::resolve(const AssemblyItemId&                          item,
                               const bool                                     subtree,
                               NCollection_List<Handle(asiVisuAsm_Instance)>&  instances) const
{
  if ( !subtree )
  {
    Handle(asiVisuAsm_Instance) instance = this->FindInstance(item);
    //
    if ( !instance.IsNull() )
      instances.Append(instance);

    return;
  }

  for ( int i = 1; i <= m_instances.Extent(); ++i )
  {
    const AssemblyItemId& candidate = m_instances.FindKey(i);

    if ( candidate.IsEqual(item) || candidate.IsChild(item) )
      instances.Append( m_instances.FindFromIndex(i) );
  }
}

//-----------------------------------------------------------------------------

void asiVisuAsm_Scene::GetSelectedItems(AssemblyItemIds& items) const
{
  if ( m_ctx.IsNull() )
    return;

  for ( m_ctx->InitSelected(); m_ctx->MoreSelected(); m_ctx->NextSelected() )
  {
    AssemblyItemId item;
    //
    if ( asiVisuAsm_Instance::GetItem(m_ctx->SelectedInteractive(), item) )
      items.Append(item);
  }
}

//-----------------------------------------------------------------------------

void asiVisuAsm_Scene::SetSelectedItems(const AssemblyItemIds& items,
                                        const bool             updateViewer)
{
  if ( m_ctx.IsNull() )
    return;

  m_ctx->ClearSelected(false);

  for ( AssemblyItemIds::Iterator it(items); it.More(); it.Next() )
  {
    Handle(asiVisuAsm_Instance) instance = this->FindInstance( it.Value() );
    //
    if ( !instance.IsNull() )
      m_ctx->AddOrRemoveSelected(instance, false);
  }

  this->UpdateSelectionBox(false);

  if ( updateViewer )
    m_ctx->UpdateCurrentViewer();
}

//-----------------------------------------------------------------------------

void asiVisuAsm_Scene::UpdateSelectionBox(const bool updateViewer)
{
  if ( m_ctx.IsNull() )
    return;

  // Drop the previous box: its extent is meaningless for a new selection.
  if ( !m_bboxPrs.IsNull() )
  {
    m_ctx->Remove(m_bboxPrs, false);
    m_bboxPrs.Nullify();
  }

  // Accumulate the world box over the selected occurrences. The box of a
  // prototype is computed once and cached, then transformed per occurrence:
  // for a heavily instanced assembly this is the difference between one
  // B-Rep traversal and one per selected occurrence.
  Bnd_Box worldBox;
  //
  for ( m_ctx->InitSelected(); m_ctx->MoreSelected(); m_ctx->NextSelected() )
  {
    Handle(asiVisuAsm_Instance)
      instance = Handle(asiVisuAsm_Instance)::DownCast( m_ctx->SelectedInteractive() );
    //
    if ( instance.IsNull() )
      continue;

    const TDF_Label& protoLabel = instance->GetPrototypeLabel();

    Bnd_Box* pProtoBox = m_protoBoxes.ChangeSeek(protoLabel);
    //
    if ( pProtoBox == nullptr )
    {
      Bnd_Box protoBox;
      //
      const TopoDS_Shape protoShape = m_doc->GetShapeTool()->GetShape(protoLabel);
      //
      if ( !protoShape.IsNull() )
        BRepBndLib::Add(protoShape, protoBox);

      pProtoBox = m_protoBoxes.Bound(protoLabel, protoBox);
    }

    if ( pProtoBox->IsVoid() )
      continue;

    worldBox.Add( pProtoBox->Transformed( instance->Transformation() ) );
  }

  if ( !worldBox.IsVoid() )
  {
    double xMin, yMin, zMin, xMax, yMax, zMax;
    worldBox.Get(xMin, yMin, zMin, xMax, yMax, zMax);

    // A degenerate box (a planar or linear part) would make MakeBox throw.
    const double diag = gp_Pnt(xMin, yMin, zMin).Distance( gp_Pnt(xMax, yMax, zMax) );
    const double pad  = ( diag > Precision::Confusion() ) ? diag*1.0e-3 : 1.0;
    //
    xMin -= pad; yMin -= pad; zMin -= pad;
    xMax += pad; yMax += pad; zMax += pad;

    try
    {
      OCC_CATCH_SIGNALS

      m_bboxPrs = new AIS_Shape( BRepPrimAPI_MakeBox( gp_Pnt(xMin, yMin, zMin),
                                                      gp_Pnt(xMax, yMax, zMax) ).Shape() );
      //
      m_bboxPrs->SetColor(Quantity_NOC_GOLD);
      m_bboxPrs->SetWidth(2.0);
      m_bboxPrs->SetZLayer(Graphic3d_ZLayerId_Top); // Never buried inside the assembly.
      m_bboxPrs->SetInfiniteState(true);            // Keep it out of FitAll.

      // Display mode 0 is wireframe; selection mode -1 makes it unpickable, so
      // the box can never be selected instead of the part it decorates.
      m_ctx->Display(m_bboxPrs, AIS_WireFrame, -1, false);
    }
    catch ( ... )
    {
      m_bboxPrs.Nullify();
    }
  }

  if ( updateViewer )
    m_ctx->UpdateCurrentViewer();
}

//-----------------------------------------------------------------------------

void asiVisuAsm_Scene::SetVisible(const AssemblyItemId& item,
                                  const bool            on,
                                  const bool            subtree,
                                  const bool            updateViewer)
{
  if ( m_ctx.IsNull() )
    return;

  NCollection_List<Handle(asiVisuAsm_Instance)> instances;
  this->resolve(item, subtree, instances);

  for ( NCollection_List<Handle(asiVisuAsm_Instance)>::Iterator it(instances); it.More(); it.Next() )
  {
    if ( on )
      m_ctx->Display(it.Value(), false);
    else
      m_ctx->Erase(it.Value(), false);
  }

  if ( updateViewer )
    m_ctx->UpdateCurrentViewer();
}

//-----------------------------------------------------------------------------

void asiVisuAsm_Scene::SetVisibleAll(const bool on,
                                     const bool updateViewer)
{
  if ( m_ctx.IsNull() )
    return;

  for ( int i = 1; i <= m_instances.Extent(); ++i )
  {
    if ( on )
      m_ctx->Display(m_instances.FindFromIndex(i), false);
    else
      m_ctx->Erase(m_instances.FindFromIndex(i), false);
  }

  if ( updateViewer )
    m_ctx->UpdateCurrentViewer();
}

//-----------------------------------------------------------------------------

bool asiVisuAsm_Scene::IsVisible(const AssemblyItemId& item) const
{
  if ( m_ctx.IsNull() )
    return false;

  Handle(asiVisuAsm_Instance) instance = this->FindInstance(item);
  //
  if ( instance.IsNull() )
    return false;

  return m_ctx->IsDisplayed(instance) ? true : false;
}

//-----------------------------------------------------------------------------

void asiVisuAsm_Scene::SetPartColor(const AssemblyItemId& item,
                                    const Quantity_Color& color,
                                    const bool            updateViewer)
{
  if ( m_ctx.IsNull() )
    return;

  Handle(asiVisuAsm_Instance) instance = this->FindInstance(item);
  //
  if ( instance.IsNull() )
    return;

  // The color has to be set on the prototype: that is where the primitives
  // live. See the warning in the header.
  Handle(asiVisuAsm_PartPrs)
    proto = Handle(asiVisuAsm_PartPrs)::DownCast( instance->ConnectedTo() );
  //
  if ( proto.IsNull() )
    return;

  proto->SetColor(color);

  // The prototype is not displayed on its own, so the context will not
  // recompute it. Push the update through the referencing instances.
  this->recomputePrototype(proto);

  if ( updateViewer )
    m_ctx->UpdateCurrentViewer();
}

//-----------------------------------------------------------------------------

void asiVisuAsm_Scene::SetPartTransparency(const AssemblyItemId& item,
                                           const double          value,
                                           const bool            updateViewer)
{
  if ( m_ctx.IsNull() )
    return;

  Handle(asiVisuAsm_Instance) instance = this->FindInstance(item);
  //
  if ( instance.IsNull() )
    return;

  Handle(asiVisuAsm_PartPrs)
    proto = Handle(asiVisuAsm_PartPrs)::DownCast( instance->ConnectedTo() );
  //
  if ( proto.IsNull() )
    return;

  proto->SetTransparency(value);

  this->recomputePrototype(proto);

  if ( updateViewer )
    m_ctx->UpdateCurrentViewer();
}

//-----------------------------------------------------------------------------

void asiVisuAsm_Scene::recomputePrototype(const Handle(asiVisuAsm_PartPrs)& proto)
{
  if ( proto.IsNull() || m_ctx.IsNull() )
    return;

  proto->SetToUpdate();

  // Every occurrence of this prototype has to re-establish its structure
  // connection, otherwise the change stays invisible.
  for ( int i = 1; i <= m_instances.Extent(); ++i )
  {
    const Handle(asiVisuAsm_Instance)& instance = m_instances.FindFromIndex(i);

    if ( instance->ConnectedTo() != proto )
      continue;

    instance->SetToUpdate();
    //
    if ( m_ctx->IsDisplayed(instance) )
      m_ctx->RecomputePrsOnly(instance, false);
  }
}
