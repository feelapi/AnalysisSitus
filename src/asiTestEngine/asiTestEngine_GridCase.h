//-----------------------------------------------------------------------------
// Created on: 16 August 2026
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

#ifndef asiTestEngine_GridCase_HeaderFile
#define asiTestEngine_GridCase_HeaderFile

// asiTestEngine includes
#include <asiTestEngine.h>

// OCCT includes
#include <Standard_Transient.hxx>
#include <Standard_Type.hxx>

// Standard includes
#include <string>

//-----------------------------------------------------------------------------

//! The toolkit-specific half of a data-driven regression suite.
//!
//! `asiTestEngine_GridRunner` sweeps a directory for the jobs having reference
//! twins and drives each of them through this interface. Everything that is not
//! specific to a toolkit - discovery, the `"bad"` / `"ignore"` markers, timing,
//! status accounting, the summary and the exit code - stays in the runner, so an
//! implementation of this class is normally under a hundred lines.
//!
//! The four steps are kept apart on purpose. The runner reads the reference
//! *before* asking for the algorithm to run, so a case which is muted for this
//! platform costs a file read instead of a full solve - that is what keeps a
//! mostly-muted grid fast enough to gate a container build on.
//!
//! One instance is reused for the whole sweep, so an implementation must reset
//! whatever it caches on every LoadReference() / Execute() call.
class asiTestEngine_GridCase : public Standard_Transient
{
  // OCCT RTTI
  DEFINE_STANDARD_RTTI_INLINE(asiTestEngine_GridCase, Standard_Transient)

public:

  virtual ~asiTestEngine_GridCase() {}

public:

  //! Reads the reference data and reports whether the case is muted, i.e.
  //! carries a `"bad"` marker (muted everywhere) or an `"ignore"` marker
  //! matching this OS.
  //!
  //! The job is passed alongside the reference because a reference is often not
  //! self-describing: the nesting suite, for one, tells a 2D case from a 3D one
  //! by a property of the job, and only then knows how to interpret the
  //! reference. This is also the natural place to cache whatever Execute() and
  //! Match() will need.
  //!
  //! \param[in]  jobFilename the job this reference belongs to.
  //! \param[in]  refFilename the reference file to read.
  //! \param[out] isMuted     true if the case must be skipped.
  //! \param[out] muteReason  why it is muted, for the log.
  //! \param[out] err         diagnostics in the case of a failure.
  //! \return false if the reference could not be read or interpreted.
  virtual bool
    LoadReference(const std::string& jobFilename,
                  const std::string& refFilename,
                  bool&              isMuted,
                  std::string&       muteReason,
                  std::string&       err) = 0;

  //! Runs the algorithm on the passed job. An implementation must suppress any
  //! artifact dumping (drawings, meshes, images): the suite is about the
  //! numbers, and writing the artifacts is what makes a sweep too slow for CI.
  //! \param[in]  jobFilename the job to run.
  //! \param[out] err         diagnostics in the case of a failure.
  //! \return false if the algorithm did not complete.
  virtual bool
    Execute(const std::string& jobFilename,
            std::string&       err) = 0;

  //! Matches the result of the last Execute() against the reference read by the
  //! last LoadReference().
  //! \param[in]  linToler linear tolerance.
  //! \param[in]  angToler angular tolerance.
  //! \param[out] err      diagnostics on a mismatch.
  //! \return false if the result does not match.
  virtual bool
    Match(const double linToler,
          const double angToler,
          std::string& err) = 0;

  //! Serializes the result of the last Execute() so that the runner can store
  //! it as the new reference. The runner carries the `"bad"` / `"ignore"`
  //! markers of the previous reference over to the new file, so an
  //! implementation must not care about them.
  //! \param[out] json the serialized result.
  //! \param[out] err  diagnostics in the case of a failure.
  //! \return false if the result could not be serialized.
  virtual bool
    ToJSON(std::string& json,
           std::string& err) = 0;

};

#endif
