//-----------------------------------------------------------------------------
// Created on: 05 September 2026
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
#include <asiUI_ViewerAsmWindow.h>

// Qt includes
#pragma warning(push, 0)
#include <QPoint>
#include <QRect>
#pragma warning(pop)

//-----------------------------------------------------------------------------

namespace
{
  //! How far a border has to move before DoResize() reports it. The tolerance
  //! is OCCT's own (see `WNT_Window::DoResize()`) and absorbs the off-by-one
  //! wobble of rounded device coordinates.
  static const int BorderTolerancePx = 2;
}

//-----------------------------------------------------------------------------

asiUI_ViewerAsmWindow::asiUI_ViewerAsmWindow(QWidget*                                widget,
                                             const Handle(Aspect_DisplayConnection)& display)
: Aspect_Window (),
  m_pWidget     (widget),
  m_iXLeft      (0),
  m_iYTop       (0),
  m_iXRight     (0),
  m_iYBottom    (0)
{
  myDisplay = display;

  if ( m_pWidget )
  {
    const QRect rect = m_pWidget->rect();
    //
    m_iXLeft   = rect.left();
    m_iYTop    = rect.top();
    m_iXRight  = rect.right();
    m_iYBottom = rect.bottom();
  }
}

//-----------------------------------------------------------------------------

Aspect_Drawable asiUI_ViewerAsmWindow::NativeHandle() const
{
  if ( !m_pWidget )
    return 0;

  return (Aspect_Drawable) m_pWidget->winId();
}

//-----------------------------------------------------------------------------

Aspect_Drawable asiUI_ViewerAsmWindow::NativeParentHandle() const
{
  QWidget* pParent = m_pWidget ? m_pWidget->parentWidget() : nullptr;
  //
  if ( !pParent )
    return 0;

  return (Aspect_Drawable) pParent->winId();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsmWindow::Size(Standard_Integer& width,
                                 Standard_Integer& height) const
{
  if ( !m_pWidget )
  {
    width = height = 0;
    return;
  }

  // Qt sizes the native window by rounding the logical extents by the same
  // scale factor, so rounding here keeps the viewport and the surface in step.
  const double ratio = this->DevicePixelRatio();
  //
  width  = qRound(m_pWidget->width()  * ratio);
  height = qRound(m_pWidget->height() * ratio);

  // A zero-sized viewport is not something the driver can be asked for. It is
  // reachable while the widget is being laid out.
  width  = qMax(width,  1);
  height = qMax(height, 1);
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsmWindow::Position(Standard_Integer& x1,
                                     Standard_Integer& y1,
                                     Standard_Integer& x2,
                                     Standard_Integer& y2) const
{
  if ( !m_pWidget )
  {
    x1 = y1 = x2 = y2 = 0;
    return;
  }

  const double ratio    = this->DevicePixelRatio();
  const QPoint topLeft  = m_pWidget->mapToGlobal( QPoint(0, 0) );

  Standard_Integer width = 0, height = 0;
  this->Size(width, height);

  x1 = qRound(topLeft.x() * ratio);
  y1 = qRound(topLeft.y() * ratio);
  x2 = x1 + width;
  y2 = y1 + height;
}

//-----------------------------------------------------------------------------

Standard_Real asiUI_ViewerAsmWindow::Ratio() const
{
  if ( !m_pWidget || !m_pWidget->height() )
    return 1.;

  // The scale factor is common to both extents, so it cancels out here and the
  // logical sizes are as good as the device ones.
  return Standard_Real( m_pWidget->width() ) / Standard_Real( m_pWidget->height() );
}

//-----------------------------------------------------------------------------

Standard_Real asiUI_ViewerAsmWindow::DevicePixelRatio() const
{
  if ( !m_pWidget )
    return 1.;

  return m_pWidget->devicePixelRatioF();
}

//-----------------------------------------------------------------------------

Standard_Boolean asiUI_ViewerAsmWindow::IsMapped() const
{
  if ( !m_pWidget )
    return Standard_False;

  return !( m_pWidget->isMinimized() || m_pWidget->isHidden() );
}

//-----------------------------------------------------------------------------

Aspect_TypeOfResize asiUI_ViewerAsmWindow::DoResize()
{
  if ( !m_pWidget || m_pWidget->isMinimized() )
    return Aspect_TOR_UNKNOWN;

  const QRect rect = m_pWidget->rect();

  int mask = 0;
  //
  if ( Abs( rect.left()   - m_iXLeft   ) > BorderTolerancePx ) mask |= 1;
  if ( Abs( rect.right()  - m_iXRight  ) > BorderTolerancePx ) mask |= 2;
  if ( Abs( rect.top()    - m_iYTop    ) > BorderTolerancePx ) mask |= 4;
  if ( Abs( rect.bottom() - m_iYBottom ) > BorderTolerancePx ) mask |= 8;

  m_iXLeft   = rect.left();
  m_iYTop    = rect.top();
  m_iXRight  = rect.right();
  m_iYBottom = rect.bottom();

  switch ( mask )
  {
    case 0:  return Aspect_TOR_NO_BORDER;
    case 1:  return Aspect_TOR_LEFT_BORDER;
    case 2:  return Aspect_TOR_RIGHT_BORDER;
    case 4:  return Aspect_TOR_TOP_BORDER;
    case 5:  return Aspect_TOR_LEFT_AND_TOP_BORDER;
    case 6:  return Aspect_TOR_TOP_AND_RIGHT_BORDER;
    case 8:  return Aspect_TOR_BOTTOM_BORDER;
    case 9:  return Aspect_TOR_BOTTOM_AND_LEFT_BORDER;
    case 10: return Aspect_TOR_RIGHT_AND_BOTTOM_BORDER;
    default: break;
  }

  return Aspect_TOR_UNKNOWN;
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsmWindow::Map() const
{
  if ( !m_pWidget )
    return;

  m_pWidget->show();
  m_pWidget->update();
}

//-----------------------------------------------------------------------------

void asiUI_ViewerAsmWindow::Unmap() const
{
  if ( !m_pWidget )
    return;

  m_pWidget->hide();
  m_pWidget->update();
}
