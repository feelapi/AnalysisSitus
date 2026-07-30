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

#ifndef asiVisuAsm_h
#define asiVisuAsm_h

#define asiVisuAsm_NotUsed(x)

#ifdef _WIN32
  #ifdef asiVisuAsm_EXPORTS
    #define asiVisuAsm_EXPORT __declspec(dllexport)
  #else
    #define asiVisuAsm_EXPORT __declspec(dllimport)
  #endif
#else
  #define asiVisuAsm_EXPORT
#endif

//-----------------------------------------------------------------------------
// DOXY group definition
//-----------------------------------------------------------------------------
//! \defgroup ASIVISUASM Assembly Visualization
//!
//! AIS-based visualization of CAD assemblies stored in XDE documents.
//!
//! Unlike \ref ASIVISU (which is VTK-based and keyed by Data Nodes), this
//! module renders an \ref asiAsm::xde::Doc directly: the geometry of every
//! *prototype* (XDE original) is computed once, and every *occurrence*
//! (assembly item) is a lightweight reference to it carrying only a local
//! transformation. This is what makes heavily instanced assemblies affordable.
//-----------------------------------------------------------------------------

#endif
