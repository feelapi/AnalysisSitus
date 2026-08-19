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

// Own include
#include <asiTestEngine_GridRunner.h>

// asiTestEngine includes
#include <asiTestEngine_Args.h>
#include <asiTestEngine_Utils.h>

// Standard includes
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>

//-----------------------------------------------------------------------------

namespace
{
  //! \return the reference filename matching the passed job.
  std::string RefFilename(const std::string& jobFilename,
                          const std::string& refExt)
  {
    std::filesystem::path path(jobFilename);
    path.replace_extension(refExt);
    return path.string();
  }

  //! Prints one summary line, e.g. "Num. succeeded: 179".
  void PrintCount(const char* label,
                  const int   value)
  {
    std::cout << label;
    //
    for ( size_t k = std::string(label).size(); k < 20; ++k )
      std::cout << ' ';

    std::cout << value << std::endl;
  }
}

//-----------------------------------------------------------------------------

bool asiTestEngine_GridRunner::ParseArgs(const int    argc,
                                         const char** argv,
                                         t_settings&  settings,
                                         std::string& err)
{
  if ( !asiTestEngine_Args::GetKeyValue(argc, argv, "test", settings.path) )
  {
    err = "`-test` expects a directory or a job filename.";
    return false;
  }

  settings.genref = asiTestEngine_Args::HasKeyword(argc, argv, "genref");

  asiTestEngine_Args::GetKeyValue(argc, argv, "linToler",  settings.linToler);
  asiTestEngine_Args::GetKeyValue(argc, argv, "angToler",  settings.angToler);
  asiTestEngine_Args::GetKeyValue(argc, argv, "outputDir", settings.outputDir);

  return true;
}

//-----------------------------------------------------------------------------

bool asiTestEngine_GridRunner::CollectCases(const std::string&        path,
                                            const std::string&        jobExt,
                                            const std::string&        refExt,
                                            std::vector<std::string>& jobs)
{
  namespace fs = std::filesystem;

  std::error_code ec;
  //
  if ( !fs::exists(path, ec) )
    return false;

  if ( !fs::is_directory(path, ec) )
  {
    jobs.push_back(path);
    return true;
  }

  for ( fs::recursive_directory_iterator it(path, ec), end; it != end; it.increment(ec) )
  {
    if ( ec || !it->is_regular_file() )
      continue;

    const fs::path& p = it->path();
    //
    if ( p.extension() != jobExt )
      continue;

    // Only the jobs having a reference twin are test cases: a grid also holds
    // auxiliary files with the same extension which are not jobs.
    fs::path ref(p); ref.replace_extension(refExt);
    //
    if ( fs::exists(ref, ec) )
      jobs.push_back( p.string() );
  }

  std::sort( jobs.begin(), jobs.end() );
  return true;
}

//-----------------------------------------------------------------------------

std::vector<std::string>
  asiTestEngine_GridRunner::ReadMarkers(const std::string& refFilename)
{
  std::vector<std::string> result;

  std::ifstream file(refFilename);
  //
  if ( !file.is_open() )
    return result;

  const char* keys[] = { "\"bad\"", "\"ignore\"", "\"ignoreReason\"" };

  std::string line;
  //
  while ( std::getline(file, line) )
  {
    // The markers are conventionally the leading properties of the object, one
    // per line, so a plain textual scan is enough and keeps the formatting.
    for ( const char* key : keys )
    {
      const size_t pos = line.find(key);
      //
      if ( pos == std::string::npos )
        continue;

      std::string trimmed = line.substr(pos);
      //
      while ( !trimmed.empty() && ( ( trimmed.back() == '\r' ) ||
                                    ( trimmed.back() == '\n' ) ) )
        trimmed.pop_back();

      if ( !trimmed.empty() && ( trimmed.back() != ',' ) )
        trimmed += ',';

      result.push_back(trimmed);
      break;
    }
  }

  return result;
}

//-----------------------------------------------------------------------------

asiTestEngine_GridRunner::asiTestEngine_GridRunner(const t_settings& settings)
: m_settings     (settings),
  m_numSucceeded (0),
  m_numFailed    (0),
  m_numBad       (0),
  m_numNoRef     (0),
  m_numGenRef    (0)
{}

//-----------------------------------------------------------------------------

bool asiTestEngine_GridRunner::writeReference(const Handle(asiTestEngine_GridCase)& driver,
                                              const std::string&                    refFilename,
                                              std::string&                          err)
{
  // Serialization writes the computed fields only, so the hand-written markers
  // of the existing reference would be dropped on regeneration, silently
  // re-arming the very cases that were muted. Carry them over verbatim.
  const std::vector<std::string> markers = ReadMarkers(refFilename);

  std::string json;
  //
  if ( !driver->ToJSON(json, err) )
    return false;

  if ( !markers.empty() )
  {
    const size_t brace = json.find('{');
    //
    if ( brace != std::string::npos )
    {
      std::string ins;
      //
      for ( const auto& m : markers )
        ins += "\n  " + m;

      json.insert(brace + 1, ins);
    }
  }

  std::ofstream file(refFilename);
  //
  if ( !file.is_open() )
  {
    err = "cannot write the reference file";
    return false;
  }

  file << json;
  file.close();

  return true;
}

//-----------------------------------------------------------------------------

int asiTestEngine_GridRunner::Run(const Handle(asiTestEngine_GridCase)& driver)
{
  if ( driver.IsNull() )
  {
    std::cerr << "Error: no test driver passed." << std::endl;
    return 1;
  }

  std::vector<std::string> jobs;
  //
  if ( !CollectCases(m_settings.path, m_settings.jobExt, m_settings.refExt, jobs) )
  {
    std::cerr << "Error: '" << m_settings.path << "' does not exist." << std::endl;
    return 1;
  }
  //
  if ( jobs.empty() )
  {
    std::cerr << "Error: no test cases (a case is a `*" << m_settings.jobExt
              << "` job having a sibling `*" << m_settings.refExt << "` file) found in '"
              << m_settings.path << "'." << std::endl;
    return 1;
  }

  std::cout << m_settings.title << " test suite: " << jobs.size()
            << " case(s) in '" << m_settings.path << "'." << std::endl;
  //
  if ( m_settings.genref )
    std::cout << "Mode: REFERENCE GENERATION." << std::endl;

  std::vector<std::string> failures;

  const auto suiteStart = std::chrono::steady_clock::now();

  for ( size_t k = 0; k < jobs.size(); ++k )
  {
    const std::string& job = jobs[k];
    const std::string  ref = ::RefFilename(job, m_settings.refExt);

    const auto caseStart = std::chrono::steady_clock::now();

    asiTestEngine_Status status = asiTestEngine_Status::Ok;
    std::string          reason;

    /* Read the reference upfront, so that a muted case is skipped without
       paying for the algorithm itself. */
    bool        isMuted = false;
    std::string muteReason, err;
    //
    if ( m_settings.genref )
    {
      status = asiTestEngine_Status::GenRef;
    }
    else if ( !driver->LoadReference(job, ref, isMuted, muteReason, err) )
    {
      status = asiTestEngine_Status::NoRef;
      reason = err;
    }
    else if ( isMuted )
    {
      status = asiTestEngine_Status::Bad;
      reason = muteReason;
    }

    /* Run and match. A failure to complete and a mismatch are both `Failed`;
       they are told apart by the reason attached to the case. */
    if ( ( status == asiTestEngine_Status::Ok ) ||
         ( status == asiTestEngine_Status::GenRef ) )
    {
      if ( !driver->Execute(job, reason) )
      {
        status = asiTestEngine_Status::Failed;
      }
      else if ( m_settings.genref )
      {
        if ( !this->writeReference(driver, ref, reason) )
          status = asiTestEngine_Status::Failed;
      }
      else if ( !driver->Match(m_settings.linToler, m_settings.angToler, reason) )
      {
        status = asiTestEngine_Status::Failed;
      }
    }

    const double caseSec = std::chrono::duration<double>(
      std::chrono::steady_clock::now() - caseStart).count();

    const char* label = "UNKNOWN";
    //
    switch ( status )
    {
      case asiTestEngine_Status::Ok:     label = "PASSED";    m_numSucceeded++; break;
      case asiTestEngine_Status::Failed: label = "FAILED";    m_numFailed++;    break;
      case asiTestEngine_Status::Bad:    label = "BAD";       m_numBad++;       break;
      case asiTestEngine_Status::NoRef:  label = "NOREF";     m_numNoRef++;     break;
      case asiTestEngine_Status::GenRef: label = "GENERATED"; m_numGenRef++;    break;
    }
    //
    if ( status == asiTestEngine_Status::Failed )
      failures.push_back(job + " : " + reason);

    // Accumulate into the per-directory group, the same grouping the Tcl test
    // engine uses for its HTML report.
    asiTestEngine_ResultGroup&
      group = m_groups( asiTestEngine_Utils::GetGroupNameFromFile(job) );
    //
    group.caseNames.push_back( job.c_str() );
    group.outFilenames.push_back( ref.c_str() );
    group.outStatuses.push_back(status);
    group.multiBodyFlags.push_back(false);

    std::cout << "[" << (k + 1) << "/" << jobs.size() << "] "
              << label << " " << job << " (" << caseSec << " sec)";
    //
    if ( !reason.empty() && ( status != asiTestEngine_Status::Ok ) )
      std::cout << " -- " << reason;
    //
    std::cout << std::endl;
  }

  const double suiteSec = std::chrono::duration<double>(
    std::chrono::steady_clock::now() - suiteStart).count();

  /* Summary. The labels match the ones the Tcl `*-run-tests` commands emit, so
     that a single CI parser covers both the scripted and the container paths. */

  std::cout << "---------------------------------------------" << std::endl;
  //
  ::PrintCount("Total cases:",     int( jobs.size() ) );
  ::PrintCount("Num. succeeded:",  m_numSucceeded);
  ::PrintCount("Num. failed:",     m_numFailed);
  ::PrintCount("Num. bad:",        m_numBad);
  ::PrintCount("Num. no-ref:",     m_numNoRef);
  ::PrintCount("Num. gen-ref:",    m_numGenRef);
  //
  std::cout << "Time:               " << suiteSec << " sec" << std::endl;
  //
  if ( !failures.empty() )
  {
    std::cout << "---------------------------------------------" << std::endl;
    //
    for ( const auto& f : failures )
      std::cout << "  " << f << std::endl;
  }

  /* Optional HTML report. */
  if ( !m_settings.outputDir.empty() )
  {
    asiTestEngine_Utils::CreateIndex(m_settings.outputDir.c_str(),
                                     m_groups,
                                     m_numSucceeded,
                                     m_numFailed,
                                     m_numBad,
                                     m_numNoRef,
                                     m_numGenRef);
  }

  return m_numFailed ? 1 : 0;
}
