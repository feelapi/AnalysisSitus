//-----------------------------------------------------------------------------
// Created on: 27 November 2015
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

// Own include
#include <asiUI_ViewerPart.h>

// asiAlgo includes
#include <asiAlgo_BuildHLR.h>
#include <asiAlgo_ComputeOutline.h>
#include <asiAlgo_FeatureAttrAngle.h>
#include <asiAlgo_FeatureAngleType.h>
#include <asiAlgo_RecognizeBlends.h>
#include <asiAlgo_RecognizeDrillHoles.h>
#include <asiAlgo_RepatchFaces.h>
#include <asiAlgo_SuppressFeatures.h>
#include <asiAlgo_Timer.h>

// asiData includes
#include <asiData_RootNode.h>

// asiVisu includes
#include <asiVisu_NodeInfo.h>
#include <asiVisu_Utils.h>

// asiUI includes
#include <asiUI_ControlsPart.h>
#include <asiUI_DialogAnnotation.h>
#include <asiUI_DialogFindEdge.h>
#include <asiUI_DialogFindFace.h>
#include <asiUI_DialogFindVertex.h>
#include <asiUI_DialogRefineTessellation.h>
#include <asiUI_IV.h>

// asiAlgo includes
#include <asiAlgo_AAG.h>
#include <asiAlgo_Join3dEdges.h>

// OCCT includes
#include <TopExp.hxx>

// asiEngine includes
#include <asiEngine_Part.h>

// VTK includes
#pragma warning(push, 0)
#include <vtkAssembly.h>
#include <vtkAxisActor2D.h>
#include <vtkCamera.h>
#include <vtkDistanceRepresentation2D.h>
#include <vtkProperty.h>
#include <vtkProperty2D.h>
#include <vtkTextActor.h>
#include <vtkTextProperty.h>
#include <vtkTextRepresentation.h>
#include <vtkTextWidget.h>
#include <vtkRenderWindow.h>
#pragma warning(pop)

// Qt-VTK includes
#pragma warning(push, 0)
#include <asiVisu_QVTKWidget.h>
#pragma warning(pop)

// Qt includes
#pragma warning(push, 0)
#include <QScreen>
#include <QApplication>
#include <QPainter>
#include <QVBoxLayout>
#pragma warning(pop)

// OCCT includes
#include <BRepPrimAPI_MakeBox.hxx>
#include <TColStd_MapIteratorOfPackedMapOfInteger.hxx>

#undef COUT_DEBUG
#if defined COUT_DEBUG
  #pragma message("===== warning: COUT_DEBUG is enabled")
#endif

#define ZOOM_FACTOR 0.1
#define DISCRETE_LINES_COLOR ActAPI_Color(40./255., 190./255., 255./255., Quantity_TOC_RGB)

namespace
{
  const int    IconSz = 20;
  const QColor Fg(170, 170, 170);
  const QColor Accent(61, 174, 233);

  QPixmap MakePm()
  {
    QPixmap pm(IconSz, IconSz);
    pm.fill(Qt::transparent);
    return pm;
  }

  //! Fit All: four corner brackets.
  QIcon MakeFitIcon()
  {
    QPixmap pm = MakePm();
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(Fg, 1.5, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    int d = 5; // bracket arm length
    // top-left
    p.drawLine(2, 2+d, 2, 2); p.drawLine(2, 2, 2+d, 2);
    // top-right
    p.drawLine(17-d, 2, 17, 2); p.drawLine(17, 2, 17, 2+d);
    // bottom-left
    p.drawLine(2, 17-d, 2, 17); p.drawLine(2, 17, 2+d, 17);
    // bottom-right
    p.drawLine(17-d, 17, 17, 17); p.drawLine(17, 17, 17, 17-d);
    // Yellow corner dots.
    QColor yellow(230, 200, 80);
    p.setPen(Qt::NoPen);
    p.setBrush(yellow);
    p.drawEllipse(QPointF(2, 2),   1.5, 1.5);
    p.drawEllipse(QPointF(17, 2),  1.5, 1.5);
    p.drawEllipse(QPointF(2, 17),  1.5, 1.5);
    p.drawEllipse(QPointF(17, 17), 1.5, 1.5);
    return QIcon(pm);
  }

  //! Reset: circular arrow.
  QIcon MakeResetIcon()
  {
    QPixmap pm = MakePm();
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(Fg, 1.5, Qt::SolidLine, Qt::RoundCap));
    p.setBrush(Qt::NoBrush);
    p.drawArc(QRect(3, 3, 13, 13), 60*16, 270*16);
    // arrowhead at ~330 degrees (bottom-right of arc)
    p.drawLine(14, 6, 17, 4);
    p.drawLine(14, 6, 17, 8);
    return QIcon(pm);
  }

  //! Stroke-rendered axis label like "+X", "-Z".
  QIcon MakeAxisLabelIcon(const QString& sign, const QString& axis)
  {
    QPixmap pm = MakePm();
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(Fg, 1.5, Qt::SolidLine, Qt::RoundCap));

    // Draw sign (+ or -) on the left, large.
    if ( sign == "+" )
    {
      p.drawLine(0, 10, 8, 10);
      p.drawLine(4, 6, 4, 14);
    }
    else
    {
      p.drawLine(0, 10, 8, 10);
    }

    // Draw axis letter with strokes, small, on the right.
    if ( axis == "X" )
    {
      p.drawLine(11, 6, 18, 14);
      p.drawLine(18, 6, 11, 14);
    }
    else if ( axis == "Y" )
    {
      p.drawLine(11, 6, 14, 10);
      p.drawLine(18, 6, 14, 10);
      p.drawLine(14, 10, 14, 14);
    }
    else // Z
    {
      p.drawLine(11, 6, 18, 6);
      p.drawLine(18, 6, 11, 14);
      p.drawLine(11, 14, 18, 14);
    }
    return QIcon(pm);
  }

  //! Zoom: bare + or - strokes.
  QIcon MakeZoomIcon(bool plus)
  {
    QPixmap pm = MakePm();
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(Fg, 1.5, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(5, 10, 15, 10);
    if ( plus )
      p.drawLine(10, 5, 10, 15);
    return QIcon(pm);
  }

  //! Orientation widget: colored XYZ axes.
  QIcon MakeAxesIcon()
  {
    QPixmap pm = MakePm();
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QPointF o(7, 14);
    p.setPen(QPen(QColor(210, 70, 70),  1.5, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(o, QPointF(18, 14));
    p.setPen(QPen(QColor(70, 180, 70),  1.5, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(o, QPointF(7, 3));
    p.setPen(QPen(QColor(70, 120, 210), 1.5, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(o, QPointF(2, 9));
    return QIcon(pm);
  }

  //! Annotate: stroke-rendered "A".
  QIcon MakeAnnotateIcon()
  {
    QPixmap pm = MakePm();
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(190, 170, 150), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    // Left leg.
    p.drawLine(QPointF(6, 15), QPointF(10, 5));
    // Right leg.
    p.drawLine(QPointF(10, 5), QPointF(14, 15));
    // Crossbar.
    p.drawLine(QPointF(7.5, 11.5), QPointF(12.5, 11.5));
    return QIcon(pm);
  }

  void MakeHLR(const Handle(asiEngine_Model)&             model,
               const vtkSmartPointer<asiVisu_PrsManager>& prsMgr,
               const asiAlgo_BuildHLR::Mode               mode,
               const t_asciiString&                       name,
               const ActAPI_Color&                        color,
               ActAPI_ProgressEntry                       progress,
               ActAPI_PlotterEntry                        plotter)
  {
    // Read part shape.
    TopoDS_Shape partShape = model->GetPartNode()->GetShape();
    //
    if ( partShape.IsNull() )
      return;

    // Root Node stores global HLR settings.
    Handle(asiData_RootNode)
      rootNode = Handle(asiData_RootNode)::DownCast( model->GetRootNode() );

    // Read projection direction.
    double dX, dY, dZ;
    //
    prsMgr->GetRenderer()->GetActiveCamera()->GetViewPlaneNormal(dX, dY, dZ);

    TIMER_NEW
    TIMER_GO

    asiAlgo_BuildHLR::ClearThreads(progress);

    // Set a filter for the hidden edges.
    asiAlgo_BuildHLR::t_outputEdges filter;
    //
    if ( rootNode->IsEnabledHiddenInHlr() )
    {
      filter.OutputHiddenSharpEdges   = true;
      filter.OutputHiddenOutlineEdges = true;
      filter.OutputHiddenSmoothEdges  = true;
      filter.OutputHiddenIsoLines     = true;
      filter.OutputHiddenSewnEdges    = true;
    }

    // Build HLR. In precise mode, we use timeout to be able to fallback to the
    // discrete HLR if the precise one takes too long (i.e., exceeds the timeout
    // defined in the root Node).
    asiAlgo_BuildHLR buildHLR(partShape, progress, plotter);
    //
    if ( mode == asiAlgo_BuildHLR::Mode_Precise )
    {
      if ( !buildHLR.PerformParallel(gp_Dir(dX, dY, dZ), 0, rootNode->GetHlrTimeout(), filter) )
      {
        progress.SendLogMessage(LogErr(Normal) << "Cannot build HLR: try increasing timeout or use "
                                                  "\"Alt+H\" key combination for enforced discrete HLR.");
        return;
      }
    }
    else
    {
      if ( !buildHLR.Perform(gp_Dir(dX, dY, dZ), asiAlgo_BuildHLR::Mode_Discrete, filter) )
      {
        progress.SendLogMessage(LogErr(Normal) << "Cannot build HLR.");
        return;
      }
    }

    TIMER_FINISH
    TIMER_COUT_RESULT_NOTIFIER(progress, "HLR projection")

    // Draw the result with the default color.
    plotter.REDRAW_SHAPE(name, buildHLR.GetResult(), color, 1., true);
  }

  void MakeHLRBox(const Handle(asiEngine_Model)& model,
                  const asiAlgo_BuildHLR::Mode   mode,
                  const t_asciiString&           name,
                  const ActAPI_Color&            color,
                  ActAPI_ProgressEntry           progress,
                  ActAPI_PlotterEntry            plotter)
  {
    // Read part shape.
    TopoDS_Shape partShape = model->GetPartNode()->GetShape();
    //
    if ( partShape.IsNull() )
      return;

    // Root Node stores global HLR settings.
    Handle(asiData_RootNode)
      rootNode = Handle(asiData_RootNode)::DownCast( model->GetRootNode() );

    // Bounding box of the shape.
    double xMin, yMin, zMin, xMax, yMax, zMax;
    asiAlgo_Utils::Bounds(partShape, xMin, yMin, zMin, xMax, yMax, zMax, 0., false);

    const double padding = Min(xMax - xMin, Min(yMax - yMin, zMax - zMin))*0.2;
    //
    xMin -= padding;
    yMin -= padding;
    zMin -= padding;
    xMax += padding;
    yMax += padding;
    zMax += padding;

    // Create bounding box to draw it.
    TopoDS_Shape bndbox = BRepPrimAPI_MakeBox( gp_Pnt(xMin, yMin, zMin), gp_Pnt(xMax, yMax, zMax) );
    //
    plotter.REDRAW_SHAPE( "bbox",
                           bndbox,
                           ActAPI_Color(40./255., 40./255., 40./255., Quantity_TOC_RGB),
                           1.0 );

    // Projection directions.
    std::vector<gp_Dir> dirs;
    dirs.push_back(  gp::DX() );
    dirs.push_back( -gp::DX() );
    dirs.push_back(  gp::DY() );
    dirs.push_back( -gp::DY() );
    dirs.push_back(  gp::DZ() );
    dirs.push_back( -gp::DZ() );

    // Set a filter for the hidden edges.
    asiAlgo_BuildHLR::t_outputEdges filter;
    //
    if ( Handle(asiData_RootNode)::DownCast( model->GetRootNode() )->IsEnabledHiddenInHlr() )
    {
      filter.OutputHiddenSharpEdges   = true;
      filter.OutputHiddenOutlineEdges = true;
      filter.OutputHiddenSmoothEdges  = true;
      filter.OutputHiddenIsoLines     = true;
      filter.OutputHiddenSewnEdges    = true;
    }

    TIMER_NEW
    TIMER_GO

    asiAlgo_BuildHLR::ClearThreads(progress);

    // Prepare HLR tool.
    asiAlgo_BuildHLR buildHLR( partShape,
                               progress,
                               plotter );
    //
    size_t memchunk = 0;
    //
    for ( const auto& dir : dirs )
    {
      if ( mode == asiAlgo_BuildHLR::Mode_Precise )
      {
        if ( !buildHLR.PerformParallel(dir, memchunk, rootNode->GetHlrTimeout(), filter) )
        {
          progress.SendLogMessage(LogErr(Normal) << "Cannot build HLR: try increasing timeout or use "
                                                    "\"Alt+H\" key combination for enforced discrete HLR.");
          return;
        }
      }
      else
      {
        if ( !buildHLR.Perform(dir, asiAlgo_BuildHLR::Mode_Discrete, filter) )
        {
          progress.SendLogMessage(LogErr(Normal) << "Cannot build HLR.");
          return;
        }
      }
      //
      memchunk += 2;

      TopoDS_Shape proj = buildHLR.GetResult();

      // Prepare a local reference frame for the projection.
      double projXmin, projYmin, projZmin, projXmax, projYmax, projZmax;
      asiAlgo_Utils::Bounds(proj, projXmin, projYmin, projZmin, projXmax, projYmax, projZmax, 0., false);
      //
      gp_Ax3               T_B( gp_Pnt( (projXmin + projXmax)*0.5,
                                        (projYmin + projYmax)*0.5,
                                        (projZmin + projZmax)*0.5), dir );
      //
      std::optional<gp_Ax3> T_A = asiAlgo_Utils::GetBboxSideFrame(dir, xMin, yMin, zMin, xMax, yMax, zMax);
      //
      if ( !T_A.has_value() )
        continue;

      gp_Trsf T = asiAlgo_Utils::GetAlignmentTrsf(*T_A, T_B);
      //
      proj.Move(T);

      std::string projName = name.ToCString();
      projName += "_";
      projName += asiAlgo_Utils::DirectionName(dir);

      // Draw the result with the default color.
      plotter.REDRAW_SHAPE( projName.c_str(),
                            proj,
                            color,
                            1.,
                            true );
    }

    TIMER_FINISH
    TIMER_COUT_RESULT_NOTIFIER(progress, "HLR box projection")
  }

  void MakeHLROutline(const Handle(asiEngine_Model)&             model,
                      asiAlgo_ComputeOutline::Mode               mode,
                      const vtkSmartPointer<asiVisu_PrsManager>& prsMgr,
                      const t_asciiString&                       name,
                      const ActAPI_Color&                        color,
                      ActAPI_ProgressEntry                       progress,
                      ActAPI_PlotterEntry                        plotter)
  {
    TIMER_NEW
    TIMER_GO

    Handle(asiData_PartNode) geom_n = model->GetPartNode();

    // Get indices of the active sub-shapes.
    Handle(TColStd_HPackedMapOfInteger)
      gids = geom_n->GetFaceRepresentation()->GetSelectedFaces();

    if ( gids.IsNull() )
    {
      return;
    }

    TColStd_PackedMapOfInteger sel = gids->Map();

    if ( geom_n->GetAAG().IsNull() )
    {
      progress.SendLogMessage( LogErr(Normal) << "Null AAG. Part data is incomplete." );
      return;
    }

    // Get sub-shapes map.
    const TopTools_IndexedMapOfShape&
      allSubShapes = geom_n->GetAAG()->RequestMapOfSubShapes();

    // Get map of faces.
    const TopTools_IndexedMapOfShape&
      allFaces = geom_n->GetAAG()->GetMapOfFaces();

    // Loop over the selected faces.
    asiAlgo_Feature fids;
    //
    for ( TColStd_PackedMapOfInteger::Iterator git(sel); git.More(); git.Next() )
    {
      const int globalId = git.Key();
      //
      if ( globalId < 1 || globalId > allSubShapes.Extent() )
      {
        continue;
      }

      // Get sub-shape.
      const TopoDS_Shape& subShape = allSubShapes(globalId);

      // Get pedigree index.
      const int pedigreeId = allFaces.FindIndex(subShape);
      fids.Add(pedigreeId);
    }

    // Read part shape.
    TopoDS_Shape partShape = geom_n->GetAAG()->GetMasterShape();
    //
    if ( partShape.IsNull() )
      return;

    // Read projection direction.
    double dX, dY, dZ;
    //
    prsMgr->GetRenderer()->GetActiveCamera()->GetViewPlaneNormal(dX, dY, dZ);

    gp_Dir dir( dX, dY, dZ );

    asiAlgo_ComputeOutline outliner( partShape, progress, plotter );

    outliner.SetLinearTolerance( 0.01 );
    outliner.SetDomain( fids );

    TopoDS_Compound outlineWires;

    if ( !outliner.Perform( dir, outlineWires, mode ) )
    {
      return;
    }

    // Draw the result with the default color.
    plotter.REDRAW_SHAPE( name,
                          outlineWires,
                          color,
                          1.,
                          true );

    TIMER_FINISH

    if ( mode == asiAlgo_ComputeOutline::Mode_Precise )
      TIMER_COUT_RESULT_NOTIFIER(progress, "HLR outline projection")
    else
      TIMER_COUT_RESULT_NOTIFIER(progress, "DHLR outline projection")
  }
}

//-----------------------------------------------------------------------------

void GetPickedSubshapeIds(const Handle(asiVisu_ActorPickerResult)& pick_res,
                          std::vector<int>&                        picked_subshape_IDs,
                          std::vector<ActAPI_DataObjectId>&        picked_node_IDs)
{
  Handle(asiVisu_CellPickerResult)
    cellPickRes = Handle(asiVisu_CellPickerResult)::DownCast(pick_res);

  const vtkSmartPointer<vtkActor>&  picked_actor  = cellPickRes->GetPickedActor();
  const TColStd_PackedMapOfInteger& subshape_mask = cellPickRes->GetPickedElementIds();

  if ( !picked_actor.GetPointer() )
    return; // Nothing selected

  // Retrieve Node information
  asiVisu_NodeInfo* pNodeInfo = asiVisu_NodeInfo::Retrieve(picked_actor);
  //
  if ( !pNodeInfo )
    return;

  // Retrieve the corresponding Node ID by picked Actor
  ActAPI_DataObjectId picked_node_id = pNodeInfo->GetNodeId();

  // Fill coherent collections of references: sub-shape IDs against owning Nodes
  for ( TColStd_MapIteratorOfPackedMapOfInteger maskIt(subshape_mask); maskIt.More(); maskIt.Next() )
  {
    picked_subshape_IDs.push_back( maskIt.Key() );
    picked_node_IDs.push_back(picked_node_id);
  }

#if defined COUT_DEBUG
  if ( picked_subshape_IDs.size() )
  {
    std::cout << "Picked sub-shapes:";
    for ( size_t k = 0; k < picked_subshape_IDs.size(); ++k )
    {
      std::cout << " " << picked_subshape_IDs[k] << " [" << picked_node_IDs[k].ToCString() << "]";
    }
    std::cout << std::endl;
  }
#endif
}

//-----------------------------------------------------------------------------

//! Creates a new instance of viewer.
//! \param[in] model             Data Model instance.
//! \param[in] enableInteraction enables/disables interaction mechanisms.
//! \param[in] isOffscreen       enables/disables offscreen rendering mode.
//! \param[in] progress          progress notifier.
//! \param[in] plotter           imperative plotter.
//! \param[in] parent            parent widget.
asiUI_ViewerPart::asiUI_ViewerPart(const Handle(asiEngine_Model)& model,
                                   const bool                     enableInteraction,
                                   const bool                     isOffscreen,
                                   ActAPI_ProgressEntry           progress,
                                   ActAPI_PlotterEntry            plotter,
                                   QWidget*                       parent)
: asiUI_Viewer(progress, plotter, parent), m_model(model)
{
  // Initialize presentation manager along with QVTK widget
  m_prs_mgr = vtkSmartPointer<asiVisu_PrsManager>::New();
  //
  m_prs_mgr->SetModel(model);
  m_prs_mgr->Initialize(this, isOffscreen);
  m_prs_mgr->SetInteractionMode(asiVisu_PrsManager::InteractionMode_3D);
  m_prs_mgr->SetSelectionMode(SelectionMode_Face);

  // Widgets and layouts
  asiVisu_QVTKWidget* pViewer     = m_prs_mgr->GetQVTKWidget();
  QVBoxLayout*        pBaseLayout = new QVBoxLayout(this);

  // Create toolbar
  m_toolBar = new QToolBar(this);
  m_toolBar->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Minimum);

  // Create actions
  this->createActions();

  // Configure layout
  pBaseLayout->addWidget(m_toolBar, 0);
  pBaseLayout->addWidget(pViewer,   1);
  //
  pBaseLayout->setSpacing(0);
  pBaseLayout->setContentsMargins(0, 0, 0, 0);

  /* ===================================
   *  Setting up picking infrastructure
   * =================================== */

  if ( enableInteraction )
  {
    // Initialize Callback instance for Pick operation
    m_pickCallback = vtkSmartPointer<asiUI_PickCallback>::New();
    m_pickCallback->SetViewer(this);
    m_pickCallback->SetModel(m_model);
    m_pickCallback->SetPickerTypes(PickerType_Cell);

    // Initialize Callback instance for handling events related to Part viewer
    m_partCallback = vtkSmartPointer<asiUI_PartCallback>::New();
    m_partCallback->SetViewer(this);

    // Set observer for picking
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_PICK_DEFAULT) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_PICK_DEFAULT, m_pickCallback);

    // Set observer for detection
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_DETECT_DEFAULT) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_DETECT_DEFAULT, m_pickCallback);

    // Set observer for finding face
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_FIND_FACE) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_FIND_FACE, m_partCallback);

    // Set observer for finding edge
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_FIND_EDGE) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_FIND_EDGE, m_partCallback);

    // Set observer for finding vertex
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_FIND_VERTEX) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_FIND_VERTEX, m_partCallback);

    // Set observer for tessellation refinement
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_REFINE_TESSELLATION) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_REFINE_TESSELLATION, m_partCallback);

    // Set observer for selecting all faces
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_SELECT_ALL) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_SELECT_ALL, m_partCallback);

    // Set observer for HLR
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_BUILD_HLR) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_BUILD_HLR, m_partCallback);

    // Set observer for discrete HLR
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_BUILD_HLR_DISCR) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_BUILD_HLR_DISCR, m_partCallback);

    // Set observer for HLR (box mode)
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_BUILD_HLR_BOX) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_BUILD_HLR_BOX, m_partCallback);

    // Set observer for discrete HLR (box mode)
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_BUILD_HLR_DISCR_BOX) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_BUILD_HLR_DISCR_BOX, m_partCallback);

    // Set observer for HLR (outline mode)
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_BUILD_HLR_OUTLINE) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_BUILD_HLR_OUTLINE, m_partCallback);

    // Set observer for discrete HLR (outline mode)
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_BUILD_HLR_OUTLINE_DISCR) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_BUILD_HLR_OUTLINE_DISCR, m_partCallback);

    // Set observer for defeaturing
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_DEFEATURE) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_DEFEATURE, m_partCallback);

    // Set observer for measuring
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_MEASURE) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_MEASURE, m_partCallback);

    // Set observer for repatching
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_REPATCH) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_REPATCH, m_partCallback);

    // Set observer for smooth face selection on double-click
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_DOUBLE_CLICK) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_DOUBLE_CLICK, m_partCallback);

    // Set observer for edge joining ("J")
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_JOIN) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_JOIN, m_partCallback);

    // Get notified once a sub-shape is picked
    connect( m_pickCallback, SIGNAL( picked() ), this, SLOT( onSubShapesPicked() ) );
    connect( m_pickCallback, SIGNAL( picked() ), this, SLOT( onWhateverPicked() ) );

    // Get notified once a sub-shape is highlighted
    connect(m_pickCallback, SIGNAL(highlighted()), this, SLOT( onWhateverHighlighted() ) );

    // Get notified about part events
    connect( m_partCallback, SIGNAL( findFace() ),             this, SLOT( onFindFace() ) );
    connect( m_partCallback, SIGNAL( findEdge() ),             this, SLOT( onFindEdge() ) );
    connect( m_partCallback, SIGNAL( findVertex() ),           this, SLOT( onFindVertex() ) );
    connect( m_partCallback, SIGNAL( refineTessellation() ),   this, SLOT( onRefineTessellation() ) );
    connect( m_partCallback, SIGNAL( buildHLR() ),             this, SLOT( onBuildHLR() ) );
    connect( m_partCallback, SIGNAL( buildHLRDiscr() ),        this, SLOT( onBuildHLRDiscr() ) );
    connect( m_partCallback, SIGNAL( buildHLRBox() ),          this, SLOT( onBuildHLRBox() ) );
    connect( m_partCallback, SIGNAL( buildHLRDiscrBox() ),     this, SLOT( onBuildHLRDiscrBox() ) );
    connect( m_partCallback, SIGNAL( selectAll() ),            this, SLOT( onSelectAll() ) );
    connect( m_partCallback, SIGNAL( defeature() ),            this, SLOT( onDefeature() ) );
    connect( m_partCallback, SIGNAL( buildHLROutline() ),      this, SLOT( onBuildHLROutline() ) );
    connect( m_partCallback, SIGNAL( buildHLRDiscrOutline() ),  this, SLOT( onBuildHLRDiscrOutline() ) );
    connect( m_partCallback, SIGNAL( measure() ),               this, SLOT( onMeasure() ) );
    connect( m_partCallback, SIGNAL( repatch() ),               this, SLOT( onRepatch() ) );
    connect( m_partCallback, SIGNAL( selectSmoothFaces() ),     this, SLOT( onSelectSmoothFaces() ) );
    connect( m_partCallback, SIGNAL( joinEdges() ),             this, SLOT( onJoinEdges() ) );

    /* ===============================
     *  Setting up rotation callbacks
     * =============================== */

    // Initialize Callback instance for rotation
    m_rotoCallback = vtkSmartPointer<asiUI_RotationCallback>::New();
    m_rotoCallback->SetViewer(this);

    // Set observer for starting rotation
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_ROTATION_START) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_ROTATION_START, m_rotoCallback);

    // Set observer for ending rotation
    if ( !m_prs_mgr->GetDefaultInteractorStyle()->HasObserver(EVENT_ROTATION_END) )
      m_prs_mgr->GetDefaultInteractorStyle()->AddObserver(EVENT_ROTATION_END, m_rotoCallback);
  }

  // Renderer.
  vtkRenderer* pRenderer = m_prs_mgr->GetRenderer();
  pRenderer->SetRenderWindow( m_prs_mgr->GetRenderWindow() );

  /* ======================================
   *  Initialize camera orientation widget
   * ====================================== */

  m_cameraWidget = vtkSmartPointer<asiVisu_CameraOrientationWidget>::New();
  m_cameraWidget->SetParentRenderer(pRenderer);

  /* =====================================
   *  Finalize initial state of the scene
   * ===================================== */

  if ( pViewer )
  {
    pViewer->setContextMenuPolicy(Qt::CustomContextMenu);
    connect( pViewer, SIGNAL ( customContextMenuRequested(const QPoint&) ),
             this,    SLOT   ( onContextMenu(const QPoint&) ) );

    this->onResetView();
  }
}

//-----------------------------------------------------------------------------

//! Destructor.
asiUI_ViewerPart::~asiUI_ViewerPart()
{}

//-----------------------------------------------------------------------------

//! \return size hint.
QSize asiUI_ViewerPart::sizeHint() const
{
  QScreen* screen = QApplication::primaryScreen(); QRect screenGeom = screen->geometry();
  const int side   = std::min( screenGeom.height(), screenGeom.width() );
  const int width  = (int) (side*0.25);
  const int height = (int) (side*0.5);

  QSize s(width, height);
  return s;
}

//-----------------------------------------------------------------------------

//! Updates viewer.
void asiUI_ViewerPart::Repaint()
{
  if ( m_prs_mgr->GetQVTKWidget() )
    m_prs_mgr->GetQVTKWidget()->renderWindow()->Render();
}

//-----------------------------------------------------------------------------

//! Resets view.
void asiUI_ViewerPart::onResetView()
{
  asiVisu_Utils::ResetCamera( m_prs_mgr->GetRenderer() );
  //
  this->Repaint();
}

//-----------------------------------------------------------------------------

//! Fits view to the contents.
void asiUI_ViewerPart::onFitAll()
{
  asiVisu_Utils::AdjustCamera( m_prs_mgr->GetRenderer(),
                               m_prs_mgr->PropsByTrihedron() );
  //
  this->Repaint();
}

//-----------------------------------------------------------------------------

//! Callback for picking event.
void asiUI_ViewerPart::onWhateverPicked()
{
  // Access picking results.
  const asiVisu_ActualSelection&          sel      = m_prs_mgr->GetCurrentSelection();
  const Handle(asiVisu_CellPickerResult)& pick_res = sel.GetLastCellPickerResult(SelectionNature_Persistent);

  // Let commands do custom job.
  for ( const auto& cmd : m_pickCommands )
    cmd->Exec();

  // We don't care of picking logic here and let the listener react.
  emit whateverPicked( pick_res.get() );
}

//-----------------------------------------------------------------------------

//! Callback for picking event.
void asiUI_ViewerPart::onSubShapesPicked()
{
  // Access picking results
  const asiVisu_ActualSelection&           sel      = m_prs_mgr->GetCurrentSelection();
  const Handle(asiVisu_ActorPickerResult)& pick_res = sel.GetLastCellPickerResult(SelectionNature_Persistent);

  // Special processing for Part Node
  Handle(asiData_PartNode) geom_n = m_model->GetPartNode();
  //
  if ( geom_n.IsNull() || !geom_n->IsWellFormed() )
  {
    if ( pick_res->IsSelectionFace() )
      emit facePicked( pick_res.get() );
    //
    else if ( pick_res->IsSelectionEdge() )
      emit edgePicked( pick_res.get() );
    //
    else if ( pick_res->IsSelectionVertex() )
      emit vertexPicked( pick_res.get() );

    return; // No target Node to proceed with
  }

  if ( !m_prs_mgr->IsPresented(geom_n) )
    return;

  //---------------------------------------------------------------------------
  // Retrieve current selection
  //---------------------------------------------------------------------------

  if ( pick_res->IsSelectionFace() )
  {
    // Prepare arrays for selected elements
    std::vector<int>                 picked_face_IDs;
    std::vector<ActAPI_DataObjectId> picked_node_IDs;

    // Prepare cumulative set of all picked element IDs
    GetPickedSubshapeIds(pick_res, picked_face_IDs, picked_node_IDs);

    //-------------------------------------------------------------------------
    // Store active selection in the Data Model
    //-------------------------------------------------------------------------

    if ( !m_model->HasOpenCommand() )
      m_model->OpenCommand(); // tx start
    //
    {
      // Store index of the active face
      if ( picked_face_IDs.size() )
      {
        geom_n->GetFaceRepresentation()     ->SetSelectedFaces(picked_face_IDs);
        geom_n->GetFaceRepresentation()     ->SetUScaleCoeff  (1.);
        geom_n->GetFaceRepresentation()     ->SetVScaleCoeff  (1.);
        geom_n->GetNormsRepresentation()    ->SetSelectedFaces(picked_face_IDs);
        geom_n->GetSurfaceRepresentation()  ->SetSelectedFaces(picked_face_IDs);
        geom_n->GetContourRepresentation()  ->SetSelectedFaces(picked_face_IDs);
        geom_n->GetHatchingRepresentation() ->SetSelectedFaces(picked_face_IDs);
      }
      else // Reset stored indices
      {
        geom_n->GetFaceRepresentation()     ->SetSelectedFace(0);
        geom_n->GetFaceRepresentation()     ->SetUScaleCoeff (1.);
        geom_n->GetFaceRepresentation()     ->SetVScaleCoeff (1.);
        geom_n->GetNormsRepresentation()    ->SetSelectedFace(0);
        geom_n->GetSurfaceRepresentation()  ->SetSelectedFace(0);
        geom_n->GetContourRepresentation()  ->SetSelectedFace(0);
        geom_n->GetHatchingRepresentation() ->SetSelectedFace(0);
      }
    }
    if ( m_model->HasOpenCommand() )
      m_model->CommitCommand(); // tx commit

    //-------------------------------------------------------------------------
    // Notify
    //-------------------------------------------------------------------------

    emit facePicked( pick_res.get() );
  }
  else if ( pick_res->IsSelectionEdge() )
  {
    // Prepare arrays for selected elements
    std::vector<int>                 picked_edge_IDs;
    std::vector<ActAPI_DataObjectId> picked_node_IDs;

    // Prepare cumulative set of all picked element IDs
    GetPickedSubshapeIds(pick_res, picked_edge_IDs, picked_node_IDs);

    //-------------------------------------------------------------------------
    // Store active selection in the Data Model
    //-------------------------------------------------------------------------

    m_model->OpenCommand(); // tx start
    {
      // Store indices of the active edges
      if ( picked_edge_IDs.size() )
      {
        geom_n->GetEdgeRepresentation()  ->SetSelectedEdges(picked_edge_IDs);
        geom_n->GetCurveRepresentation() ->SetSelectedEdges(picked_edge_IDs);
      }
      else // Reset stored indices
      {
        geom_n->GetEdgeRepresentation()  ->SetSelectedEdge(0);
        geom_n->GetCurveRepresentation() ->SetSelectedEdge(0);
      }
    }
    m_model->CommitCommand(); // tx commit

    //-------------------------------------------------------------------------
    // Notify
    //-------------------------------------------------------------------------

    emit edgePicked( pick_res.get() );
  }
  else if ( pick_res->IsSelectionVertex() )
  {
    // Prepare arrays for selected elements
    std::vector<int>                 picked_vertex_IDs;
    std::vector<ActAPI_DataObjectId> picked_node_IDs;

    // Prepare cumulative set of all picked element IDs
    GetPickedSubshapeIds(pick_res, picked_vertex_IDs, picked_node_IDs);

    //-------------------------------------------------------------------------
    // Store active selection in the Data Model
    //-------------------------------------------------------------------------

    m_model->OpenCommand(); // tx start
    {
      // Store index of the active edge
      if ( picked_vertex_IDs.size() )
      {
        geom_n->GetVertexRepresentation()->SetSelectedVertex(picked_vertex_IDs[0]);
      }
      else // Reset stored indices
      {
        geom_n->GetVertexRepresentation()->SetSelectedVertex(0);
      }
    }
    m_model->CommitCommand(); // tx commit

    //-------------------------------------------------------------------------
    // Notify
    //-------------------------------------------------------------------------

    emit vertexPicked( pick_res.get() );
  }
}

//-----------------------------------------------------------------------------

//! Callback for highlighting event.
void asiUI_ViewerPart::onWhateverHighlighted()
{
  // Access picking results
  const asiVisu_ActualSelection&           sel           = m_prs_mgr->GetCurrentSelection();
  const Handle(asiVisu_ActorPickerResult)& highlight_res = sel.GetLastCellPickerResult(SelectionNature_Detection);

  //if (highlight_res->IsSelectionFace())
  //  emit faceHighlighted(highlight_res.get());
  ////
  //else if (highlight_res->IsSelectionEdge())
  //  emit edgeHighlighted(highlight_res.get());
  ////
  //else if (highlight_res->IsSelectionVertex())
  //  emit vertexHighlighted(highlight_res.get());

  /*else*/
    emit whateverHighlighted(highlight_res.get());

  return;
}

//-----------------------------------------------------------------------------

//! Callback for face find request.
void asiUI_ViewerPart::onFindFace()
{
  // Run dialog (make it a static object to preserve the contents)
  static asiUI_DialogFindFace*
    wFindFace = new asiUI_DialogFindFace(m_model,
                                         this->PrsMgr(),
                                         this,
                                         m_progress,
                                         m_plotter);
  //
  wFindFace->show();
}

//-----------------------------------------------------------------------------

//! Callback for edge find request.
void asiUI_ViewerPart::onFindEdge()
{
  // Run dialog
  static asiUI_DialogFindEdge*
    wFindEdge = new asiUI_DialogFindEdge(m_model, this->PrsMgr(), this);
  //
  wFindEdge->show();
}

//-----------------------------------------------------------------------------

//! Callback for vertex find request.
void asiUI_ViewerPart::onFindVertex()
{
  // Run dialog
  static asiUI_DialogFindVertex*
    wFindVertex = new asiUI_DialogFindVertex(m_model, this->PrsMgr(), this);
  //
  wFindVertex->show();
}

//-----------------------------------------------------------------------------

//! Callback for tessellation refinement.
void asiUI_ViewerPart::onRefineTessellation()
{
  // Run dialog
  asiUI_DialogRefineTessellation*
    wRefineTessellation = new asiUI_DialogRefineTessellation(m_model, this->PrsMgr(), this);
  //
  wRefineTessellation->show();
}

//-----------------------------------------------------------------------------

//! Callback for constructing HLR representation.
void asiUI_ViewerPart::onBuildHLR()
{
  ::MakeHLR(m_model,
            this->PrsMgr(),
            asiAlgo_BuildHLR::Mode_Precise,
           "HLR",
            Color_White,
            m_progress,
            m_plotter);
}

//-----------------------------------------------------------------------------

//! Callback for constructing discrete HLR representation.
void asiUI_ViewerPart::onBuildHLRDiscr()
{
  ::MakeHLR(m_model,
            this->PrsMgr(),
            asiAlgo_BuildHLR::Mode_Discrete,
           "DHLR",
            DISCRETE_LINES_COLOR,
            m_progress,
            m_plotter);
}

//-----------------------------------------------------------------------------

//! Callback for constructing boxy HLR representation.
void asiUI_ViewerPart::onBuildHLRBox()
{
  ::MakeHLRBox(m_model,
               asiAlgo_BuildHLR::Mode_Precise,
              "HLR",
               Color_White,
               m_progress,
               m_plotter);
}

//-----------------------------------------------------------------------------

//! Callback for constructing discrete boxy HLR representation.
void asiUI_ViewerPart::onBuildHLRDiscrBox()
{
  ::MakeHLRBox(m_model,
               asiAlgo_BuildHLR::Mode_Discrete,
              "DHLR",
               DISCRETE_LINES_COLOR,
               m_progress,
               m_plotter);
}

//-----------------------------------------------------------------------------

//! Callback for constructing outline HLR representation.
void asiUI_ViewerPart::onBuildHLROutline()
{
  ::MakeHLROutline(m_model,
                   asiAlgo_ComputeOutline::Mode_Precise,
                   this->PrsMgr(),
                  "HLROutline",
                   Color_White,
                   m_progress,
                   m_plotter);
}

//-----------------------------------------------------------------------------

//! Callback for constructing discrete outline HLR representation.
void asiUI_ViewerPart::onBuildHLRDiscrOutline()
{
  ::MakeHLROutline(m_model,
                   asiAlgo_ComputeOutline::Mode_Discrete,
                   this->PrsMgr(),
                  "DHLROutline",
                   DISCRETE_LINES_COLOR,
                   m_progress,
                   m_plotter);
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onContextMenu(const QPoint& pos)
{
  asiVisu_QVTKWidget* pViewer   = m_prs_mgr->GetQVTKWidget();
  QPoint              globalPos = pViewer->mapToGlobal(pos);

  emit contextMenu(globalPos);
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onDefaultView()
{
  asiVisu_Utils::ResetCamera( m_prs_mgr->GetRenderer() );
  asiVisu_Utils::AdjustCamera( m_prs_mgr->GetRenderer(), m_prs_mgr->PropsByTrihedron() );
  //
  this->Repaint();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onBackView()
{
  asiVisu_Utils::CameraOnBack( m_prs_mgr->GetRenderer() );
  asiVisu_Utils::AdjustCamera( m_prs_mgr->GetRenderer(), m_prs_mgr->PropsByTrihedron() );
  //
  this->Repaint();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onBottomView()
{
  asiVisu_Utils::CameraOnBottom( m_prs_mgr->GetRenderer() );
  asiVisu_Utils::AdjustCamera( m_prs_mgr->GetRenderer(), m_prs_mgr->PropsByTrihedron() );
  //
  this->Repaint();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onFrontView()
{
  asiVisu_Utils::CameraOnFront( m_prs_mgr->GetRenderer() );
  asiVisu_Utils::AdjustCamera( m_prs_mgr->GetRenderer(), m_prs_mgr->PropsByTrihedron() );
  //
  this->Repaint();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onLeftView()
{
  asiVisu_Utils::CameraOnLeft( m_prs_mgr->GetRenderer() );
  asiVisu_Utils::AdjustCamera( m_prs_mgr->GetRenderer(), m_prs_mgr->PropsByTrihedron() );
  //
  this->Repaint();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onRightView()
{
  asiVisu_Utils::CameraOnRight( m_prs_mgr->GetRenderer() );
  asiVisu_Utils::AdjustCamera( m_prs_mgr->GetRenderer(), m_prs_mgr->PropsByTrihedron() );
  //
  this->Repaint();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onTopView()
{
  asiVisu_Utils::CameraOnTop( m_prs_mgr->GetRenderer() );
  asiVisu_Utils::AdjustCamera( m_prs_mgr->GetRenderer(), m_prs_mgr->PropsByTrihedron() );
  //
  this->Repaint();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onZoomIn()
{
  asiVisu_Utils::Zoom( m_prs_mgr->GetRenderer(), 1 + ZOOM_FACTOR );
  //
  this->Repaint();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onZoomOut()
{
  asiVisu_Utils::Zoom( m_prs_mgr->GetRenderer(), 1 - ZOOM_FACTOR );
  //
  this->Repaint();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onSelectAll()
{
  asiEngine_Part partApi(m_model, m_prs_mgr, m_progress, m_plotter);

  Handle(asiAlgo_AAG) aag = partApi.GetAAG();
  //
  if ( aag.IsNull() )
    return;

  asiAlgo_Feature fids;
  aag->GetAllFaces(fids);

  partApi.HighlightFaces(fids);
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onSelectSmoothFaces()
{
  asiEngine_Part partApi(m_model, m_prs_mgr, m_progress, m_plotter);

  // Get the face that was picked with the first click of the double-click.
  asiAlgo_Feature seedFaces;
  partApi.GetHighlightedFaces(seedFaces);
  //
  if ( seedFaces.IsEmpty() )
    return;

  // Get AAG (must have been computed and stored in the Part node).
  Handle(asiAlgo_AAG) aag = partApi.GetAAG();
  //
  if ( aag.IsNull() )
    return;

  // Use the first seed face as the feature-recognition entry point.
  const int faceId = asiAlgo_Feature::Iterator(seedFaces).Key();

  TIMER_NEW
  TIMER_GO

  // --- Stage 1: blend recognition ---
  {
    asiAlgo_RecognizeBlends blendRec(aag);
    //
    if ( blendRec.Perform(1e100) )
    {
      std::vector<asiAlgo_BlendChain> chains;
      blendRec.GetChains(chains);

      for ( const auto& chain : chains )
      {
        if ( chain.first.Extent() <= 1 )
          continue; // Not interesting to autoselect.

        if ( chain.first.Contains(faceId) )
        {
          TIMER_FINISH
          TIMER_COUT_RESULT_NOTIFIER_IF(m_progress, "Recognized as a blend chain", 0.1)

          partApi.HighlightFaces(chain.first);
          return;
        }
      }
    }
  }

  // --- Stage 2: hole recognition ---
  {
    asiAlgo_Feature seedSet;
    seedSet.Add(faceId);

    asiAlgo_RecognizeDrillHoles holeRec(aag, true);
    //
    if ( holeRec.Perform() )
    {
      const asiAlgo_Feature& holeIds = holeRec.GetResultIndices();
      //
      if ( !holeIds.IsEmpty() && holeIds.Contains(faceId) )
      {
        TIMER_FINISH
        TIMER_COUT_RESULT_NOTIFIER_IF(m_progress, "Recognized as a drilled hole", 0.1)

        aag->PushSubgraph(holeIds);
        {
          std::vector<asiAlgo_Feature> ccomps;
          aag->GetConnectedComponents(ccomps);
          //
          for ( const auto& ccomp : ccomps )
          {
            if ( ccomp.Contains(faceId) )
            {
              partApi.HighlightFaces(ccomp);
              break;
            }
          }
        }
        aag->PopSubgraph();
        return;
      }
    }
  }

  // --- Stage 3: smooth BFS fallback ---
  asiAlgo_Feature result;
  asiAlgo_Feature worklist;
  //
  for ( asiAlgo_Feature::Iterator it(seedFaces); it.More(); it.Next() )
  {
    result.Add( it.Key() );
    worklist.Add( it.Key() );
  }
  //
  while ( !worklist.IsEmpty() )
  {
    // Pop the first element from the worklist.
    asiAlgo_Feature::Iterator wit(worklist);
    const int currentFace = wit.Key();
    worklist.Remove(currentFace);

    // Iterate over all neighbors of the current face.
    const asiAlgo_Feature& neighbors = aag->GetNeighbors(currentFace);
    //
    for ( asiAlgo_Feature::Iterator nit(neighbors); nit.More(); nit.Next() )
    {
      const int neighborFace = nit.Key();
      //
      if ( result.Contains(neighborFace) )
        continue; // already in the result set

      // Check if the arc between the two faces is smooth.
      asiAlgo_AAG::t_arc arc(currentFace, neighborFace);
      //
      if ( !aag->HasArcAttributes(arc) )
        continue;

      const Handle(asiAlgo_FeatureAttr)& arcAttrBase = aag->GetArcAttribute(arc);
      //
      Handle(asiAlgo_FeatureAttrAngle)
        arcAttrAngle = Handle(asiAlgo_FeatureAttrAngle)::DownCast(arcAttrBase);
      //
      if ( arcAttrAngle.IsNull() )
        continue;

      if ( asiAlgo_FeatureAngle::IsSmooth( arcAttrAngle->GetAngleType() ) )
      {
        result.Add(neighborFace);
        worklist.Add(neighborFace);
      }
    }
  }

  TIMER_FINISH
  TIMER_COUT_RESULT_NOTIFIER_IF(m_progress, "Propagated by smooth transitions", 0.1)

  partApi.HighlightFaces(result);
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onDefeature()
{
  asiEngine_Part partApi(m_model, m_prs_mgr, m_progress, m_plotter);

  TopoDS_Shape initShape = partApi.GetShape();
  //
  if ( initShape.IsNull() )
    return;

  Handle(asiData_PartNode) part_n = m_model->GetPartNode();

  // Get selected faces.
  asiAlgo_Feature features, unsuppressed;
  partApi.GetHighlightedFaces(features);

  // Suppress.
  TopoDS_Shape              resShape;
  Handle(BRepTools_History) resHistory;
  //
  asiAlgo_SuppressFeatures suppress(m_progress);
  //
  if ( !suppress(initShape, features, true, resShape, unsuppressed, resHistory) )
    return;

  // Prepare native history.
  Handle(asiAlgo_History)
    H = asiAlgo_History::Create(initShape, resHistory);

  // Update data model.
  m_model->OpenCommand();
  {
    // Make sure to store the history.
    if ( part_n->HasNaming() )
    {
      part_n->GetNaming()->SetHistory(H);
    }
    //
    partApi.Update(resShape, H);
  }
  m_model->CommitCommand();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onRepatch()
{
  asiEngine_Part partApi(m_model, m_prs_mgr, m_progress, m_plotter);

  TopoDS_Shape shape = partApi.GetShape();
  //
  if ( shape.IsNull() )
    return;

  // Get selected faces.
  asiAlgo_Feature fids;
  partApi.GetHighlightedFaces(fids);
  //
  if ( fids.IsEmpty() )
    return;

  // Repatch.
  asiAlgo_RepatchFaces repatcher(shape, m_progress, m_plotter);
  //
  if ( !repatcher.Perform(fids) )
    return;

  // Update data model.
  m_model->OpenCommand();
  {
    partApi.Update( repatcher.GetResult() );
  }
  m_model->CommitCommand();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onJoinEdges()
{
  asiEngine_Part partApi(m_model, m_prs_mgr, m_progress, m_plotter);

  Handle(asiData_PartNode) part_n = m_model->GetPartNode();

  // Get AAG to access edges by their indices.
  Handle(asiAlgo_AAG) aag = partApi.GetAAG();
  //
  if ( aag.IsNull() )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "AAG is null.");
    return;
  }

  // Get the highlighted edges.
  asiAlgo_Feature edgeIndices;
  partApi.GetHighlightedEdges(edgeIndices);
  //
  if ( edgeIndices.Extent() < 2 )
  {
    m_progress.SendLogMessage(LogWarn(Normal) << "Please, select at least two edges to concatenate.");
    return;
  }

  // Map the selected edge indices to the corresponding shapes.
  TopTools_IndexedMapOfShape shapeEdges;
  TopExp::MapShapes(aag->GetMasterShape(), TopAbs_EDGE, shapeEdges);
  //
  TopTools_IndexedMapOfShape selectedEdges;
  for ( asiAlgo_Feature::Iterator it(edgeIndices); it.More(); it.Next() )
  {
    selectedEdges.Add( shapeEdges(it.Key()).Located( TopLoc_Location() ) );
  }

  /* ===================
   *  Concatenate edges.
   * =================== */

  asiAlgo_Join3dEdges joiner(aag->GetMasterShape(), m_progress, m_plotter);
  //
  if ( !joiner.Perform(selectedEdges) )
  {
    m_progress.SendLogMessage(LogErr(Normal) << "Edge concatenation failed.");
    return;
  }

  // Update Data Model.
  m_model->OpenCommand();
  {
    partApi.Update( joiner.Result() );
  }
  m_model->CommitCommand();

  // Actualize.
  m_prs_mgr->Actualize(part_n);

  m_progress.SendLogMessage( LogInfo(Normal) << "Joined edges with ids %1, %2."
                                             << edgeIndices.GetMinimalMapped()
                                             << edgeIndices.GetMaximalMapped() );
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onMeasure()
{
  if ( m_distanceWidget.Get() && m_distanceWidget->GetEnabled() )
  {
    hideDistanceRuler();
  }
  else
  {
    setCursor(Qt::CrossCursor);

    // Reinitialize the widget.
    m_distanceWidget = vtkSmartPointer<asiVisu_DistanceWidget>::New();
    m_distanceWidget->SetInteractor( m_prs_mgr->GetRenderWindow()->GetInteractor() );
    m_distanceWidget->CreateDefaultRepresentation();
    //
    vtkDistanceRepresentation2D*
      pRepr = static_cast<vtkDistanceRepresentation2D*>( m_distanceWidget->GetRepresentation() );
    //
    pRepr->SetRulerMode(false);
    pRepr->SetLabelFormat("%-#6.3g mm");
    pRepr->GetAxis()->GetProperty()->SetColor(1., 1., 1.);
    pRepr->GetAxis()->GetTitleTextProperty()->SetFontSize(22);
    pRepr->GetAxis()->GetTitleTextProperty()->SetFontFamilyToCourier();
    pRepr->GetAxis()->GetTitleTextProperty()->SetItalic(false);
    pRepr->GetAxis()->GetTitleTextProperty()->SetShadow(false);
    pRepr->GetAxis()->UseFontSizeFromPropertyOn();
    pRepr->GetAxis()->SetFontFactor(2.);
    //
    m_distanceWidget->On();
  }
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onRotationStarted()
{
  hideDistanceRuler();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::createActions()
{
  m_toolBar->setIconSize(QSize(IconSz, IconSz));
  m_toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
  m_toolBar->setStyleSheet(
    "QToolBar { spacing: 1px; padding: 2px; }"
    "QToolButton { padding: 3px; border: none; border-radius: 3px; }"
    "QToolButton:hover { background: rgba(255,255,255,30); }"
    "QToolButton:pressed { background: rgba(255,255,255,50); }"
    "QToolButton:checked { background: rgba(61,174,233,80); }"
  );

  QAction* pFitAllAction     = new QAction(MakeFitIcon(),                "", this);
  QAction* pResetViewAction  = new QAction(MakeResetIcon(),              "", this);
  QAction* pFrontViewAction  = new QAction(MakeAxisLabelIcon("+", "X"),  "", this);
  QAction* pBackViewAction   = new QAction(MakeAxisLabelIcon("-", "X"),  "", this);
  QAction* pLeftViewAction   = new QAction(MakeAxisLabelIcon("-", "Y"),  "", this);
  QAction* pRightViewAction  = new QAction(MakeAxisLabelIcon("+", "Y"),  "", this);
  QAction* pTopViewAction    = new QAction(MakeAxisLabelIcon("+", "Z"),  "", this);
  QAction* pBottomViewAction = new QAction(MakeAxisLabelIcon("-", "Z"),  "", this);
  QAction* pZoomInAction     = new QAction(MakeZoomIcon(true),                 "", this);
  QAction* pZoomOutAction    = new QAction(MakeZoomIcon(false),                "", this);
  QAction* pOrientAction     = new QAction(MakeAxesIcon(),                     "", this);
  QAction* pAnnotateAction   = new QAction(MakeAnnotateIcon(),                 "", this);

  pFitAllAction->setToolTip("Fit All");
  pResetViewAction->setToolTip("Reset View");
  pFrontViewAction->setToolTip("Front");
  pBackViewAction->setToolTip("Back");
  pLeftViewAction->setToolTip("Left");
  pRightViewAction->setToolTip("Right");
  pTopViewAction->setToolTip("Top");
  pBottomViewAction->setToolTip("Bottom");
  pZoomInAction->setToolTip("Zoom In");
  pZoomOutAction->setToolTip("Zoom Out");
  pOrientAction->setToolTip("Toggle Orientation Widget");
  pOrientAction->setCheckable(true);
  pOrientAction->setChecked(false);
  pAnnotateAction->setToolTip("Add Annotation");

  connect( pFitAllAction,     SIGNAL( triggered()     ), this, SLOT( onFitAll              () ) );
  connect( pResetViewAction,  SIGNAL( triggered()     ), this, SLOT( onDefaultView         () ) );
  connect( pBackViewAction,   SIGNAL( triggered()     ), this, SLOT( onBackView            () ) );
  connect( pBottomViewAction, SIGNAL( triggered()     ), this, SLOT( onBottomView          () ) );
  connect( pFrontViewAction,  SIGNAL( triggered()     ), this, SLOT( onFrontView           () ) );
  connect( pLeftViewAction,   SIGNAL( triggered()     ), this, SLOT( onLeftView            () ) );
  connect( pRightViewAction,  SIGNAL( triggered()     ), this, SLOT( onRightView           () ) );
  connect( pTopViewAction,    SIGNAL( triggered()     ), this, SLOT( onTopView             () ) );
  connect( pZoomInAction,     SIGNAL( triggered()     ), this, SLOT( onZoomIn              () ) );
  connect( pZoomOutAction,    SIGNAL( triggered()     ), this, SLOT( onZoomOut             () ) );
  connect( pOrientAction,     SIGNAL( toggled(bool)   ), this, SLOT( onToggleOrientation(bool) ) );
  connect( pAnnotateAction,  SIGNAL( triggered()     ), this, SLOT( onAnnotate             () ) );

  m_toolBar->addAction(pFitAllAction);
  m_toolBar->addAction(pResetViewAction);
  m_toolBar->addSeparator();
  m_toolBar->addAction(pFrontViewAction);
  m_toolBar->addAction(pBackViewAction);
  m_toolBar->addAction(pLeftViewAction);
  m_toolBar->addAction(pRightViewAction);
  m_toolBar->addAction(pTopViewAction);
  m_toolBar->addAction(pBottomViewAction);
  m_toolBar->addSeparator();
  m_toolBar->addAction(pZoomInAction);
  m_toolBar->addAction(pZoomOutAction);
  m_toolBar->addSeparator();
  m_toolBar->addAction(pOrientAction);
  m_toolBar->addAction(pAnnotateAction);
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onToggleOrientation(bool on)
{
  if ( m_cameraWidget )
  {
    if ( on )
      m_cameraWidget->On();
    else
      m_cameraWidget->Off();

    m_prs_mgr->GetRenderWindow()->Render();
  }
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::onAnnotate()
{
  asiUI_DialogAnnotation dlg(this);

  if ( dlg.exec() != QDialog::Accepted )
    return;

  const QString text     = dlg.GetText();
  const QColor  color    = dlg.GetColor();
  const int     fontSize = dlg.GetFontSize();

  // Create a movable text widget.
  vtkSmartPointer<vtkTextWidget> textWidget = vtkSmartPointer<vtkTextWidget>::New();
  textWidget->SelectableOff();
  textWidget->ResizableOn();

  vtkTextRepresentation* textRep = vtkTextRepresentation::SafeDownCast(textWidget->GetRepresentation());

  vtkSmartPointer<vtkTextActor> textActor = vtkSmartPointer<vtkTextActor>::New();
  textRep->SetTextActor(textActor);

  textActor->SetInput(text.toUtf8().constData());
  textActor->GetTextProperty()->SetFontSize(fontSize);
  textActor->GetTextProperty()->SetColor(color.redF(), color.greenF(), color.blueF());
  textActor->GetTextProperty()->SetJustificationToLeft();
  textActor->GetTextProperty()->SetVerticalJustificationToBottom();
  textActor->GetTextProperty()->SetFontFamilyToArial();
  textActor->GetTextProperty()->BoldOn();

  // Place in the center of the viewport.
  textRep->GetPositionCoordinate()->SetValue(0.35, 0.5);
  textRep->GetPosition2Coordinate()->SetValue(0.3, 0.1);

  vtkRenderer* ren = m_prs_mgr->GetRenderer();
  textWidget->SetInteractor(ren->GetRenderWindow()->GetInteractor());
  textWidget->SetDefaultRenderer(ren);
  textWidget->SetCurrentRenderer(ren);
  textWidget->On();

  // Keep alive — store in a list.
  m_annotations.push_back(textWidget);

  m_prs_mgr->GetRenderWindow()->Render();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerPart::hideDistanceRuler()
{
  if ( m_distanceWidget.Get() )
  {
    m_distanceWidget->Off();
    setCursor(Qt::ArrowCursor);
  }
}
