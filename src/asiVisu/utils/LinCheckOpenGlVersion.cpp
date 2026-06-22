//-----------------------------------------------------------------------------
// Created on: 12 April 2026
//-----------------------------------------------------------------------------
// Copyright (c) 2026-present, Quaoar Studio LLC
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
#include "LinCheckOpenGlVersion.h"

#if !defined(_WIN32) && !defined(__APPLE__)

#include <EGL/egl.h>
#include <GL/gl.h>

#include <iostream>

#ifndef GL_MAJOR_VERSION
#define GL_MAJOR_VERSION 0x821B
#endif
#ifndef GL_MINOR_VERSION
#define GL_MINOR_VERSION 0x821C
#endif

LinCheckOpenGlVersion::LinCheckOpenGlVersion()
{
  EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
  if ( display == EGL_NO_DISPLAY )
  {
    std::cout << "[LinCheckOpenGlVersion] Cannot get EGL display." << std::endl;
    return;
  }

  if ( !eglInitialize(display, nullptr, nullptr) )
  {
    std::cout << "[LinCheckOpenGlVersion] Cannot initialize EGL." << std::endl;
    return;
  }

  // Request an OpenGL-compatible config.
  EGLint configAttribs[] = {
    EGL_SURFACE_TYPE,    EGL_PBUFFER_BIT,
    EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
    EGL_NONE
  };

  EGLConfig config;
  EGLint    numConfigs;

  if ( !eglChooseConfig(display, configAttribs, &config, 1, &numConfigs) || numConfigs == 0 )
  {
    std::cout << "[LinCheckOpenGlVersion] Cannot choose EGL config." << std::endl;
    eglTerminate(display);
    return;
  }

  eglBindAPI(EGL_OPENGL_API);

  EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT, nullptr);
  //
  if ( context == EGL_NO_CONTEXT )
  {
    std::cout << "[LinCheckOpenGlVersion] Cannot create EGL context." << std::endl;
    eglTerminate(display);
    return;
  }

  // Create a small pbuffer surface to make the context current.
  EGLint pbufferAttribs[] = {
    EGL_WIDTH,  1,
    EGL_HEIGHT, 1,
    EGL_NONE
  };

  EGLSurface surface = eglCreatePbufferSurface(display, config, pbufferAttribs);
  //
  if ( surface == EGL_NO_SURFACE )
  {
    // Try surfaceless context (EGL 1.5+).
    if ( !eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, context) )
    {
      std::cout << "[LinCheckOpenGlVersion] Cannot make EGL context current." << std::endl;
      eglDestroyContext(display, context);
      eglTerminate(display);
      return;
    }
  }
  else
  {
    eglMakeCurrent(display, surface, surface, context);
  }

  // Query OpenGL strings.
  const char* versionStr  = reinterpret_cast<const char*>( glGetString(GL_VERSION) );
  const char* rendererStr = reinterpret_cast<const char*>( glGetString(GL_RENDERER) );
  const char* vendorStr   = reinterpret_cast<const char*>( glGetString(GL_VENDOR) );

  if ( versionStr )  this->version  = versionStr;
  if ( rendererStr ) this->renderer = rendererStr;
  if ( vendorStr )   this->vendor   = vendorStr;

  // Query numeric version.
  glGetIntegerv(GL_MAJOR_VERSION, &this->glMajorVersion);
  glGetIntegerv(GL_MINOR_VERSION, &this->glMinorVersion);

  // Cleanup.
  eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
  //
  if ( surface != EGL_NO_SURFACE )
    eglDestroySurface(display, surface);
  //
  eglDestroyContext(display, context);
  eglTerminate(display);
}

bool LinCheckOpenGlVersion::hasVersion_3_2()
{
  int majorCheck = 3;
  int minorCheck = 2;

  if ( this->glMajorVersion > majorCheck )
    return true;

  if ( this->glMajorVersion == majorCheck && this->glMinorVersion >= minorCheck )
    return true;

  return false;
}

#elif defined(__APPLE__)

// macOS has no EGL/GLX; the GL context is managed by Cocoa/VTK. Provide a
// trivial stub so the cross-platform caller compiles and links. Modern macOS
// always exposes an OpenGL profile >= 3.2.
LinCheckOpenGlVersion::LinCheckOpenGlVersion()
{}

bool LinCheckOpenGlVersion::hasVersion_3_2()
{
  return true;
}

#endif
