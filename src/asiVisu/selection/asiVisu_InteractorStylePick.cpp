//-----------------------------------------------------------------------------
// Created on: 28 November 2015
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
#include <asiVisu_InteractorStylePick.h>

// VTK includes
#include <vtkCallbackCommand.h>
#include <vtkCamera.h>
#include <vtkObjectFactory.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>

// Standard includes
#include <algorithm>

// Qt includes
#pragma warning(push, 0)
#include <QPoint>
#pragma warning(pop)

vtkStandardNewMacro(asiVisu_InteractorStylePick)

//! Default constructor.
asiVisu_InteractorStylePick::asiVisu_InteractorStylePick()
: vtkInteractorStyleTrackballCamera (),
  m_bIsLeftButtonDown               (false),
  m_bIsRightButtonDown              (false),
  m_bIsRotation                     (false),
  m_bIsDoubleClick                  (false)
{
  m_pPickInput = new asiVisu_PickInput();
  //
  m_PickedPos[0]     = m_PickedPos[1]     = 0;
  m_RightDownPos[0]  = m_RightDownPos[1]  = 0;
}

//! Default destructor.
asiVisu_InteractorStylePick::~asiVisu_InteractorStylePick() 
{
  delete m_pPickInput;
}

//! Prohibited copy constructor.
asiVisu_InteractorStylePick::asiVisu_InteractorStylePick(const asiVisu_InteractorStylePick&)
: vtkInteractorStyleTrackballCamera (),
  m_pPickInput                      (nullptr),
  m_bIsLeftButtonDown               (false),
  m_bIsRightButtonDown              (false),
  m_bIsRotation                     (false),
  m_bIsDoubleClick                  (false)
{
}

//! Prohibited assignment operator.
void asiVisu_InteractorStylePick::operator=(const asiVisu_InteractorStylePick&)
{}

//! Sets Renderer instance.
//! \param theRenderer [in] Renderer instance to set.
void asiVisu_InteractorStylePick::SetRenderer(const vtkSmartPointer<vtkRenderer>& theRenderer)
{
  m_renderer = theRenderer;
}

//! Returns Renderer instance.
//! \return Renderer instance.
const vtkSmartPointer<vtkRenderer>& asiVisu_InteractorStylePick::GetRenderer() const
{
  return m_renderer;
}

//! Callback for "Mouse Move" event.
void asiVisu_InteractorStylePick::OnMouseMove()
{
  // Invoke basic method
  vtkInteractorStyleTrackballCamera::OnMouseMove();

  m_PickedPos[0] = this->Interactor->GetEventPosition()[0];
  m_PickedPos[1] = this->Interactor->GetEventPosition()[1];

  std::pair<int, int> pickPoint = {m_PickedPos[0], m_PickedPos[1]};
  m_pPickInput->Start      = pickPoint;
  m_pPickInput->Finish     = pickPoint;
  m_pPickInput->IsMultiple = false;

  if ( m_bIsLeftButtonDown )
  {
    if ( !m_bIsRotation )
      m_bIsRotation = true;

    this->InvokeEvent(EVENT_ROTATION_START, m_pPickInput);
    return;
  }

  // Invoke observers
  if ( !m_bIsRotation )
    this->InvokeEvent(EVENT_DETECT_DEFAULT, m_pPickInput);
  //
  if ( m_bIsLeftButtonDown && !this->Interactor->GetShiftKey() )
  {
    this->InvokeEvent(EVENT_ROTATION_START, m_pPickInput);
    //
    for ( NCollection_Sequence<unsigned long>::Iterator it(m_rotationCallbackIds);
          it.More(); it.Next() )
    {
      this->InvokeEvent( it.Value() );
    }
  }
}

void asiVisu_InteractorStylePick::OnRightButtonDown()
{
  this->FindPokedRenderer(this->Interactor->GetEventPosition()[0],
                          this->Interactor->GetEventPosition()[1]);

  if ( this->CurrentRenderer == nullptr )
    return;

  m_bIsRightButtonDown = true;
  m_RightDownPos[0]    = this->Interactor->GetEventPosition()[0];
  m_RightDownPos[1]    = this->Interactor->GetEventPosition()[1];

  if ( this->Interactor->GetControlKey() )
    this->StartDolly();
  else
    this->StartPan();
}

//-----------------------------------------------------------------------------

void asiVisu_InteractorStylePick::OnRightButtonUp()
{
  m_bIsRightButtonDown = false;

  switch ( this->State )
  {
    case VTKIS_DOLLY:
      this->EndDolly();
      break;
    case VTKIS_PAN:
      this->EndPan();
      break;
    default:
      break;
  }
}

//-----------------------------------------------------------------------------

void asiVisu_InteractorStylePick::dollyToPosition(double factor)
{
  this->FindPokedRenderer(this->Interactor->GetEventPosition()[0],
                          this->Interactor->GetEventPosition()[1]);
  //
  if ( this->CurrentRenderer == nullptr )
    return;

  vtkCamera* camera = this->CurrentRenderer->GetActiveCamera();

  // Cursor position in display coordinates.
  const int cx = this->Interactor->GetEventPosition()[0];
  const int cy = this->Interactor->GetEventPosition()[1];

  // Convert cursor to world before zoom.
  double worldBefore[4];
  {
    double viewFocus[4];
    camera->GetFocalPoint(viewFocus);
    this->ComputeWorldToDisplay(viewFocus[0], viewFocus[1], viewFocus[2], viewFocus);
    this->ComputeDisplayToWorld(cx, cy, viewFocus[2], worldBefore);
  }

  // Dolly.
  if ( camera->GetParallelProjection() )
    camera->SetParallelScale( camera->GetParallelScale() / factor );
  else
    camera->Dolly(factor);

  // Convert cursor to world after zoom.
  double worldAfter[4];
  {
    double viewFocus[4];
    camera->GetFocalPoint(viewFocus);
    this->ComputeWorldToDisplay(viewFocus[0], viewFocus[1], viewFocus[2], viewFocus);
    this->ComputeDisplayToWorld(cx, cy, viewFocus[2], worldAfter);
  }

  // Pan so the point under the cursor stays put.
  double dx = worldBefore[0] - worldAfter[0];
  double dy = worldBefore[1] - worldAfter[1];
  double dz = worldBefore[2] - worldAfter[2];

  double fp[3], pos[3];
  camera->GetFocalPoint(fp);
  camera->GetPosition(pos);

  camera->SetFocalPoint(fp[0]  + dx, fp[1]  + dy, fp[2]  + dz);
  camera->SetPosition  (pos[0] + dx, pos[1] + dy, pos[2] + dz);

  if ( this->AutoAdjustCameraClippingRange )
    this->CurrentRenderer->ResetCameraClippingRange();

  if ( this->Interactor->GetLightFollowCamera() )
    this->CurrentRenderer->UpdateLightsGeometryToFollowCamera();

  this->Interactor->Render();
}

//-----------------------------------------------------------------------------

void asiVisu_InteractorStylePick::OnMouseWheelForward()
{
  double factor = this->MotionFactor * 0.2 * this->MouseWheelMotionFactor;
  this->dollyToPosition( pow(1.1, factor) );
}

//-----------------------------------------------------------------------------

void asiVisu_InteractorStylePick::OnMouseWheelBackward()
{
  double factor = this->MotionFactor * -0.2 * this->MouseWheelMotionFactor;
  this->dollyToPosition( pow(1.1, factor) );
}

//! Callback for "Left Button Down" event.
void asiVisu_InteractorStylePick::OnLeftButtonDown()
{
  this->FindPokedRenderer(this->Interactor->GetEventPosition()[0],
                          this->Interactor->GetEventPosition()[1]);

  if ( this->CurrentRenderer == nullptr )
    return;

  m_bIsLeftButtonDown = true;

  m_PickedPos[0] = this->Interactor->GetEventPosition()[0];
  m_PickedPos[1] = this->Interactor->GetEventPosition()[1];

  this->StartRotate();
}

//! Callback for "Left Button Double Click" event.
void asiVisu_InteractorStylePick::OnLeftButtonDoubleClick()
{
  this->FindPokedRenderer(this->Interactor->GetEventPosition()[0],
                          this->Interactor->GetEventPosition()[1]);

  if ( this->CurrentRenderer == nullptr )
    return;

  m_bIsDoubleClick = true;
  this->InvokeEvent(EVENT_DOUBLE_CLICK, nullptr);
}

//! Callback for "Left Button Up" event.
void asiVisu_InteractorStylePick::OnLeftButtonUp()
{
  vtkInteractorStyleTrackballCamera::OnLeftButtonUp();
  m_bIsLeftButtonDown = false;

  const int pos[2] = { this->Interactor->GetEventPosition()[0],
                       this->Interactor->GetEventPosition()[1] };
  //
  if ( pos[0] == m_PickedPos[0] && pos[1] == m_PickedPos[1] )
  {
    std::pair<int, int> pickPoint = {m_PickedPos[0], m_PickedPos[1]};
    m_pPickInput->Start  = pickPoint;
    m_pPickInput->Finish = pickPoint;

    if ( this->Interactor->GetShiftKey() )
    {
      m_pPickInput->IsMultiple = true;
    }
    else
    {
      m_pPickInput->IsMultiple = false;
    }

    // Invoke observers. Skip the pick if this up event is the second half
    // of a double-click: the smooth selection was already applied on the
    // down event, and we must not overwrite it.
    if ( !m_bIsRotation && !m_bIsDoubleClick )
      this->InvokeEvent(EVENT_PICK_DEFAULT, m_pPickInput);
  }
  else
  {
    m_PickedPos[0] = pos[0];
    m_PickedPos[1] = pos[1];
  }

  m_bIsDoubleClick = false;

  // Invoke observers
  m_bIsRotation = false;
  this->EndRotate();
  this->InvokeEvent(EVENT_ROTATION_END, nullptr);
}

//-----------------------------------------------------------------------------

//! Callback for "Key Press" event.
void asiVisu_InteractorStylePick::OnKeyPress()
{
  std::string key = this->Interactor->GetKeySym();

  if ( this->Interactor->GetControlKey() && key == "f" )
    this->InvokeEvent(EVENT_FIND_FACE);
  //
  else if ( this->Interactor->GetControlKey() && key == "e" )
    this->InvokeEvent(EVENT_FIND_EDGE);
  //
  else if ( this->Interactor->GetControlKey() && key == "v" )
    this->InvokeEvent(EVENT_FIND_VERTEX);
  //
  else if ( this->Interactor->GetControlKey() && key == "t" )
    this->InvokeEvent(EVENT_REFINE_TESSELLATION);
  //
  else if ( this->Interactor->GetControlKey() && key == "a" )
    this->InvokeEvent(EVENT_SELECT_ALL);
  //
  else if ( key == "h" )
    this->Interactor->GetAltKey() ? this->InvokeEvent(EVENT_BUILD_HLR_DISCR) :
                                    this->InvokeEvent(EVENT_BUILD_HLR);
  //
  else if ( key == "b" )
    this->Interactor->GetAltKey() ? this->InvokeEvent(EVENT_BUILD_HLR_DISCR_BOX) :
                                    this->InvokeEvent(EVENT_BUILD_HLR_BOX);
  //
  else if ( key == "Delete" )
    this->InvokeEvent(EVENT_DEFEATURE);
  //
  else if ( key == "m" )
    this->InvokeEvent(EVENT_MEASURE);
  //
  else if ( key == "o" )
    this->Interactor->GetAltKey() ? this->InvokeEvent(EVENT_BUILD_HLR_OUTLINE_DISCR) :
                                    this->InvokeEvent(EVENT_BUILD_HLR_OUTLINE);
  //
  else if ( key == "r" )
    this->InvokeEvent(EVENT_REPATCH);
  //
  else if ( key == "j" || key == "J" )
    this->InvokeEvent(EVENT_JOIN);
  //
  else if ( key == "Left" || key == "Right" || key == "Up" || key == "Down" )
    this->panByArrowKey(key);
}

//! Overrides default OnChar() to prevent VTK's built-in key handling
//! (e.g., "r" for camera reset) from interfering with our custom bindings.
void asiVisu_InteractorStylePick::OnChar()
{
  std::string key = this->Interactor->GetKeySym();

  // Suppress VTK defaults for keys we handle in OnKeyPress().
  // Note: "j" is also VTK's joystick-mode toggle, so it must be suppressed here.
  if ( key == "r" || key == "h" || key == "b" || key == "m" || key == "o" || key == "j" ||
       key == "Left" || key == "Right" || key == "Up" || key == "Down" )
    return;

  vtkInteractorStyleTrackballCamera::OnChar();
}

bool asiVisu_InteractorStylePick::IsControlPressed() const
{
  return this->Interactor ? this->Interactor->GetControlKey() : false;
}

bool asiVisu_InteractorStylePick::IsAltPressed() const
{
  return this->Interactor ? this->Interactor->GetAltKey() : false;
}

//! Callback for rotation finishing action.
void asiVisu_InteractorStylePick::EndRotate()
{
  vtkInteractorStyleTrackballCamera::EndRotate();
}

//! Pans the camera by a fixed pixel step in the direction of the arrow key.
void asiVisu_InteractorStylePick::panByArrowKey(const std::string& key)
{
  this->FindPokedRenderer(0, 0);
  //
  if ( this->CurrentRenderer == nullptr )
    return;

  vtkCamera* camera = this->CurrentRenderer->GetActiveCamera();
  //
  const int* size = this->CurrentRenderer->GetRenderWindow()->GetSize();
  const int  step = std::max(size[0], size[1]) / 20;

  int dx = 0, dy = 0;
  if      ( key == "Left"  ) dx = -step;
  else if ( key == "Right" ) dx =  step;
  else if ( key == "Up"    ) dy =  step;
  else if ( key == "Down"  ) dy = -step;

  // Compute world-space motion from the display-space pixel shift.
  double viewFocus[4];
  camera->GetFocalPoint(viewFocus);
  this->ComputeWorldToDisplay(viewFocus[0], viewFocus[1], viewFocus[2], viewFocus);

  double focalDepth = viewFocus[2];
  double newPt[4], oldPt[4];
  this->ComputeDisplayToWorld(viewFocus[0] + dx, viewFocus[1] + dy, focalDepth, newPt);
  this->ComputeDisplayToWorld(viewFocus[0],      viewFocus[1],      focalDepth, oldPt);

  double motionVector[3] = { oldPt[0] - newPt[0],
                             oldPt[1] - newPt[1],
                             oldPt[2] - newPt[2] };

  double fp[3], pos[3];
  camera->GetFocalPoint(fp);
  camera->GetPosition(pos);

  camera->SetFocalPoint(fp[0]  + motionVector[0],
                        fp[1]  + motionVector[1],
                        fp[2]  + motionVector[2]);
  camera->SetPosition(pos[0] + motionVector[0],
                      pos[1] + motionVector[1],
                      pos[2] + motionVector[2]);

  if ( this->Interactor->GetLightFollowCamera() )
    this->CurrentRenderer->UpdateLightsGeometryToFollowCamera();

  this->Interactor->Render();
}

//-----------------------------------------------------------------------------

//! Adds custom callback.
//! \param theEventID  [in] ID of callback action.
//! \param theCallback [in] command to be added.
//! \return tag of the event (see vtkObject::AddObserver() method for VTK event tags).
unsigned long asiVisu_InteractorStylePick::AddRotationCallback(unsigned long theEventID,
                                                               vtkCommand*   theCallback)
{
  m_rotationCallbackIds.Append(theEventID);
  return this->AddObserver(theEventID, theCallback);
}

//! Removes a callback with tag that is returned by AddRotationCallback() method.
//! \param theEventID [in] the event ID on which events are invoked
//! \param theTag     [in] the tag which is assigned to particular event entity.
//! \return true/false.
bool asiVisu_InteractorStylePick::RemoveRotationCallback(unsigned long theEventID,
                                                         unsigned long theTag)
{
  if ( m_rotationCallbackIds.IsEmpty() )
    return false;

  this->RemoveObserver(theTag);

  if ( !this->HasObserver(theEventID) )
    m_rotationCallbackIds.Remove(theEventID);

  return true;
}
