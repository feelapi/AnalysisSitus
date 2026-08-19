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

#ifndef asiTestEngine_GridRunner_HeaderFile
#define asiTestEngine_GridRunner_HeaderFile

// asiTestEngine includes
#include <asiTestEngine_GridCase.h>
#include <asiTestEngine_ResultGroup.h>

// Standard includes
#include <string>
#include <vector>

//-----------------------------------------------------------------------------

//! Data-driven regression suite: sweeps a directory for the jobs having
//! reference twins and matches every result against its reference.
//!
//! This is the GUI-less, scripting-less counterpart of the Tcl `*-run-tests`
//! commands, so that a regression grid can be run inside the SDK containers,
//! which ship neither visualization nor Tcl.
//!
//! Note that this is a *sibling* of asiTestEngine_Launcher rather than an
//! implementation of asiTestEngine_CaseLauncherAPI: that interface is built on
//! `AsiTestFunction` pointers, i.e. on a list of test functions fixed at compile
//! time, whereas here the list of cases is whatever is found on disk.
class asiTestEngine_GridRunner
{
public:

  //! Settings of a sweep.
  struct t_settings
  {
    std::string path;      //!< Grid directory, or a single job file.
    std::string jobExt;    //!< Extension of the job files.
    std::string refExt;    //!< Extension of the reference files.
    std::string title;     //!< Suite name for the banner.
    std::string outputDir; //!< If set, an HTML index is written there.
    bool        genref;    //!< Regenerate the references instead of matching.
    double      linToler;  //!< Linear tolerance.
    double      angToler;  //!< Angular tolerance.

    //! Default ctor. The tolerances match the defaults of the Tcl test engine.
    t_settings() : jobExt   (".json"),
                   refExt   (".ref"),
                   title    ("Test"),
                   genref   (false),
                   linToler (0.05),
                   angToler (0.01) {}
  };

public:

  //! Reads the settings off a command line, i.e. the `-test <path>`,
  //! `-genref`, `-linToler <val>`, `-angToler <val>` and `-outputDir <dir>`
  //! keywords.
  //! \param[in]     argc     the number of arguments.
  //! \param[in]     argv     the arguments.
  //! \param[in,out] settings the settings to fill in.
  //! \param[out]    err      diagnostics in the case of a failure.
  //! \return false if the command line is malformed.
  asiTestEngine_EXPORT static bool
    ParseArgs(const int    argc,
              const char** argv,
              t_settings&  settings,
              std::string& err);

  //! Collects the test cases in the given path. A case is a job file having a
  //! sibling reference file; every other file is ignored, since a grid also
  //! holds auxiliary files which are not jobs. If the path is a single file,
  //! the result holds just that one case.
  //! \param[in]  path   the directory or file to look up.
  //! \param[in]  jobExt extension of the job files.
  //! \param[in]  refExt extension of the reference files.
  //! \param[out] jobs   the job filenames, sorted for reproducibility.
  //! \return false if the path does not exist.
  asiTestEngine_EXPORT static bool
    CollectCases(const std::string&        path,
                 const std::string&        jobExt,
                 const std::string&        refExt,
                 std::vector<std::string>& jobs);

  //! Reads back the hand-written marker properties of an existing reference,
  //! i.e. the `"bad"` / `"ignore"` flags declaring a case a known failure, plus
  //! the free-text `"ignoreReason"` accompanying the latter. Serialization
  //! writes the computed fields only, so these have to be carried over manually
  //! whenever a reference is regenerated.
  //! \param[in] refFilename the reference file to scan.
  //! \return the marker lines, verbatim, each with a trailing comma.
  asiTestEngine_EXPORT static std::vector<std::string>
    ReadMarkers(const std::string& refFilename);

public:

  //! Ctor.
  //! \param[in] settings the settings of the sweep.
  asiTestEngine_EXPORT
    asiTestEngine_GridRunner(const t_settings& settings);

public:

  //! Runs the whole grid through the passed toolkit driver.
  //! \param[in] driver the toolkit-specific half of the suite.
  //! \return 0 if nothing failed, 1 otherwise, so that a caller can return this
  //!         straight from `main()` and a CI job can gate on it.
  asiTestEngine_EXPORT int
    Run(const Handle(asiTestEngine_GridCase)& driver);

public:

  //! \return the number of passed cases.
  int NumberOfSucceeded() const { return m_numSucceeded; }

  //! \return the number of failed cases.
  int NumberOfFailed() const { return m_numFailed; }

  //! \return the number of muted cases.
  int NumberOfBad() const { return m_numBad; }

  //! \return the number of cases whose reference could not be read.
  int NumberOfNoRef() const { return m_numNoRef; }

  //! \return the number of regenerated references.
  int NumberOfGenRef() const { return m_numGenRef; }

  //! \return the result groups, one per grid subdirectory.
  const asiTestEngine_ResultGroups& ResultGroups() const { return m_groups; }

protected:

  //! Regenerates the reference of the passed case.
  //! \param[in]  driver      the toolkit driver holding the fresh result.
  //! \param[in]  refFilename the reference file to write.
  //! \param[out] err         diagnostics in the case of a failure.
  //! \return false if the reference could not be written.
  bool writeReference(const Handle(asiTestEngine_GridCase)& driver,
                      const std::string&                    refFilename,
                      std::string&                          err);

protected:

  t_settings                 m_settings;     //!< Settings of the sweep.
  asiTestEngine_ResultGroups m_groups;       //!< Results, grouped by directory.
  int                        m_numSucceeded; //!< Number of passed cases.
  int                        m_numFailed;    //!< Number of failed cases.
  int                        m_numBad;       //!< Number of muted cases.
  int                        m_numNoRef;     //!< Number of unreadable references.
  int                        m_numGenRef;    //!< Number of regenerated references.

};

#endif
