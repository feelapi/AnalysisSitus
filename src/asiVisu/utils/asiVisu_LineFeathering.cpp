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

#include <asiVisu_LineFeathering.h>

#include <vtkActor.h>
#include <vtkShaderProperty.h>

//-----------------------------------------------------------------------------
// Alpha-feathered line rendering (OCCT-style).
//
// VTK's wide-line geometry shader expands each GL_LINE into a screen-space
// quad (triangle strip). We inject a "lineEdgeDist" varying that carries the
// normalized distance from center (0 at center, 1 at edge) to the fragment
// shader, where we compute a smooth alpha falloff in the outer fringe only.
//
// Combined with MSAA (>=4x) and GL_SAMPLE_ALPHA_TO_COVERAGE, the smooth
// alpha is converted to sub-pixel coverage, giving clean antialiased lines
// without geometry-shader-heavy tubes.
//
// The feather parameter controls what fraction of the line's half-width
// is used for the alpha ramp (0.0 = no feathering, 1.0 = entire line).
// Good values are 0.3-0.5 with line widths of 2.0-3.0 pixels.
//-----------------------------------------------------------------------------

void asiVisu_LineFeathering::Apply(vtkActor* actor, float feather)
{
  if ( !actor )
    return;

  vtkShaderProperty* sp = actor->GetShaderProperty();
  if ( !sp )
    return;

  // --- Geometry shader: output distance-from-center ---

  // Declare the varying.
  sp->AddGeometryShaderReplacement(
    "//VTK::Normal::Dec",
    false,
    "//VTK::Normal::Dec\n"
    "noperspective out float lineEdgeDist;\n",
    false);

  // Assign in the emit loop. ((j+1)%2 - 0.5) gives -0.5 / +0.5
  // for alternating sides; abs and scale to [0, 1].
  sp->AddGeometryShaderReplacement(
    "//VTK::Normal::Impl",
    false,
    "//VTK::Normal::Impl\n"
    "lineEdgeDist = abs(2.0 * (float((j + 1) % 2) - 0.5));\n",
    false);

  // --- Fragment shader: alpha feathering ---

  std::string featherStr = std::to_string(feather);

  sp->AddFragmentShaderReplacement(
    "//VTK::Color::Dec",
    false,
    "//VTK::Color::Dec\n"
    "noperspective in float lineEdgeDist;\n",
    false);

  // Feather only the outer fringe: fully opaque from center to
  // (1 - feather), then linear ramp to transparent at the edge.
  sp->AddFragmentShaderReplacement(
    "//VTK::Color::Impl",
    false,
    std::string(
    "//VTK::Color::Impl\n"
    "  {\n"
    "    const float feather = ") + featherStr + ";\n"
    "    float ramp = clamp((lineEdgeDist - (1.0 - feather)) / feather, 0.0, 1.0);\n"
    "    opacity *= 1.0 - ramp;\n"
    "  }\n",
    false);
}
