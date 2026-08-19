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

#ifndef asiTestEngine_Args_HeaderFile
#define asiTestEngine_Args_HeaderFile

// asiTestEngine includes
#include <asiTestEngine.h>

// asiAlgo includes
#include <asiAlgo_Utils.h>

// Standard includes
#include <string>

//-----------------------------------------------------------------------------

//! Parsing of the `-key value` command lines used by the standalone
//! executables. Every `asi*Exe` used to carry its own copy of these helpers.
namespace asiTestEngine_Args
{
  //! Checks whether the passed command-line option is the given keyword. If the
  //! reference keyword is empty, only the leading '-' is checked.
  //! \param[in] opt the option to check.
  //! \param[in] key the reference keyword, without the leading '-'.
  //! \return true if the option matches.
  inline bool IsKeyword(const std::string& opt,
                        const std::string& key = "")
  {
    if ( opt.empty() )
      return false;

    std::string key2check("-"); key2check += key;

    // With a reference keyword it is an equality check, without one it is
    // merely a test for the '-' prefix.
    if ( !key.empty() )
      return opt == key2check;

    return opt.compare(0, 1, "-") == 0;
  }

  //! Checks whether the command line contains the given keyword.
  //! \param[in]  argc the number of arguments.
  //! \param[in]  argv the arguments.
  //! \param[in]  key  the keyword to look for, without the leading '-'.
  //! \param[out] idx  the index the keyword was found at.
  //! \return true if the keyword is there.
  inline bool HasKeyword(const int          argc,
                         const char**       argv,
                         const std::string& key,
                         int&               idx)
  {
    for ( int k = 1; k < argc; ++k )
      if ( IsKeyword(argv[k], key) )
      {
        idx = k;
        return true;
      }

    return false;
  }

  //! \copydoc HasKeyword()
  inline bool HasKeyword(const int          argc,
                         const char**       argv,
                         const std::string& key)
  {
    int idx; // Not used.
    return HasKeyword(argc, argv, key, idx);
  }

  //! Reads the value following the given keyword.
  //! \param[in]  argc  the number of arguments.
  //! \param[in]  argv  the arguments.
  //! \param[in]  key   the keyword to look for, without the leading '-'.
  //! \param[out] value the value read.
  //! \return true if the keyword is there and is followed by a value.
  inline bool GetKeyValue(const int          argc,
                          const char**       argv,
                          const std::string& key,
                          std::string&       value)
  {
    for ( int k = 1; k < argc - 1; ++k )
      if ( IsKeyword(argv[k], key) )
      {
        value = argv[k+1];
        return true;
      }

    return false;
  }

  //! Variation of GetKeyValue() for any primitive type.
  //! \param[in]  argc  the number of arguments.
  //! \param[in]  argv  the arguments.
  //! \param[in]  key   the keyword to look for, without the leading '-'.
  //! \param[out] value the value read.
  //! \return true if the keyword is there and is followed by a value.
  template <typename T>
  bool GetKeyValue(const int          argc,
                   const char**       argv,
                   const std::string& key,
                   T&                 value)
  {
    std::string valueStr;
    //
    if ( !GetKeyValue(argc, argv, key, valueStr) )
      return false;

    value = asiAlgo_Utils::Str::ToNumber<T>(valueStr);
    return true;
  }
}

#endif
