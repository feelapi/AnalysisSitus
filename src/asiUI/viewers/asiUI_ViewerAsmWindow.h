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

#ifndef asiUI_ViewerAsmWindow_h
#define asiUI_ViewerAsmWindow_h

// asiUI includes
#include <asiUI.h>

// OCCT includes
#include <Aspect_DisplayConnection.hxx>
#include <Aspect_Window.hxx>

// Qt includes
#pragma warning(push, 0)
#include <QWidget>
#pragma warning(pop)

//-----------------------------------------------------------------------------

class asiUI_ViewerAsmWindow;
DEFINE_STANDARD_HANDLE(asiUI_ViewerAsmWindow, Aspect_Window)

//! `Aspect_Window` that takes its geometry from a `QWidget` rather than from
//! the native window behind it.
//!
//! Sizes are reported in *device* pixels, which is what the GL viewport is
//! measured in, while `DevicePixelRatio()` exposes the scale factor so that
//! `ConvertPointToBacking()` can lift logical Qt coordinates (mouse positions)
//! into the same units. Under Qt 5 high-DPI scaling had to be opted into and
//! the two coincided; Qt 6 enables it unconditionally, so on any display above
//! 100% they no longer do, and picking fed raw `QMouseEvent` coordinates lands
//! off target by the scale factor.
//!
//! Taking the geometry from the widget also drops the platform types:
//! `OpenGl_Window` only ever asks the window for `NativeHandle()`, so one
//! implementation serves Windows and X11 alike. OCCT recommends a window of
//! this kind for Qt applications for the same reason (see
//! `samples/qt/Common/src/OcctWindow.h` in the OCCT sources).
//!
//! The class stays internal to asiUI: exporting it would mean exporting a class
//! whose base OCCT does not export, which MSVC rightly complains about (C4275).
class asiUI_ViewerAsmWindow : public Aspect_Window
{
  DEFINE_STANDARD_RTTI_INLINE(asiUI_ViewerAsmWindow, Aspect_Window)

public:

  //! Ctor.
  //! \param[in] widget  the widget to take the geometry from. The window does
  //!                    not own it and must not outlive it.
  //! \param[in] display the display connection (X11); unused on Windows.
  asiUI_ViewerAsmWindow(QWidget*                                widget,
                        const Handle(Aspect_DisplayConnection)& display);

public:

  //! \return the native handle of the hosting widget.
  virtual Aspect_Drawable NativeHandle() const override;

  //! \return the native handle of the widget's parent, if any.
  virtual Aspect_Drawable NativeParentHandle() const override;

  //! \return the native framebuffer configuration (none: the widget's own
  //!         surface is used).
  virtual Aspect_FBConfig NativeFBConfig() const override
  {
    return nullptr;
  }

  //! Returns the size of the viewport in device pixels.
  //! \param[out] width  the viewport width.
  //! \param[out] height the viewport height.
  virtual void Size(Standard_Integer& width,
                    Standard_Integer& height) const override;

  //! Returns the position of the viewport on the screen, in device pixels.
  //! \param[out] x1 the left coordinate.
  //! \param[out] y1 the top coordinate.
  //! \param[out] x2 the right coordinate.
  //! \param[out] y2 the bottom coordinate.
  virtual void Position(Standard_Integer& x1,
                        Standard_Integer& y1,
                        Standard_Integer& x2,
                        Standard_Integer& y2) const override;

  //! \return the width/height ratio of the viewport.
  virtual Standard_Real Ratio() const override;

  //! \return the logical-to-device scale factor of the screen the widget is on.
  virtual Standard_Real DevicePixelRatio() const override;

  //! \return true if the widget is on screen.
  virtual Standard_Boolean IsMapped() const override;

  //! Qt owns the mapping, so there is nothing to apply here.
  //! \return always true.
  virtual Standard_Boolean DoMapping() const override
  {
    return Standard_True;
  }

  //! Reports which borders have moved since the previous call.
  //! \return the kind of resize.
  virtual Aspect_TypeOfResize DoResize() override;

  //! Shows the widget.
  virtual void Map() const override;

  //! Hides the widget.
  virtual void Unmap() const override;

protected:

  QWidget* m_pWidget; //!< Widget that provides the geometry.

  // Bounds as of the last DoResize(), in logical units, so that the next call
  // can tell which borders have moved.
  Standard_Integer m_iXLeft;   //!< Left bound.
  Standard_Integer m_iYTop;    //!< Top bound.
  Standard_Integer m_iXRight;  //!< Right bound.
  Standard_Integer m_iYBottom; //!< Bottom bound.

};

#endif
