//-----------------------------------------------------------------------------
// Copyright (c) 2015-present, Sergey Slyadnev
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

#ifndef asiVisu_LineFeathering_h
#define asiVisu_LineFeathering_h

#include <asiVisu.h>

class vtkActor;

//! Configures a VTK actor for OCCT-style alpha-feathered line rendering.
//! This injects shader substitutions into VTK's wide-line geometry shader
//! to output a distance-from-center varying, and into the fragment shader
//! to compute smooth alpha falloff. Combined with MSAA and
//! GL_SAMPLE_ALPHA_TO_COVERAGE, this gives clean antialiased lines
//! without geometry-shader-heavy tubes.
namespace asiVisu_LineFeathering
{
  //! Apply feathered line rendering to the given actor.
  //! The actor must have LineWidth > 1.0 for the wide-line GS to activate.
  //! \param[in] actor     the VTK actor to configure.
  //! \param[in] feather   feather width in pixels (default 1.0).
  asiVisu_EXPORT void Apply(vtkActor* actor, float feather = 1.0f);
};

#endif
