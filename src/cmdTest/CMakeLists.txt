project(cmdTest)

#------------------------------------------------------------------------------
# Configure includes
#------------------------------------------------------------------------------

INCLUDE_EIGEN()

#------------------------------------------------------------------------------
# Create library
#------------------------------------------------------------------------------

GRAB_SOURCES()

add_library(${PROJECT_NAME} SHARED ${SOURCE_FILES})

#------------------------------------------------------------------------------
# Dependencies
#------------------------------------------------------------------------------

LINK_TO(
  cmdEngine
  asiTcl
  asiAlgo
  asiActiveData
  asiAsm
  asiData
  asiVisu
  asiEngine
  asiUI
  asiTestEngine
)

LINK_MOBIUS(
  mobiusCore
  mobiusPoly
)

LINK_OCCT()

# cmdTest uses Draw_Chronometer from OCCT's Draw harness (TKDraw).
if (WIN32)
  set (cmdTest_TKDraw_LIB "TKDraw${CMAKE_STATIC_LIBRARY_SUFFIX}")
else()
  set (cmdTest_TKDraw_LIB "libTKDraw${CMAKE_SHARED_LIBRARY_SUFFIX}")
endif()
target_link_libraries(cmdTest ${3RDPARTY_OCCT_LIBRARY_DIR}/${cmdTest_TKDraw_LIB})

#------------------------------------------------------------------------------
# Installation
#------------------------------------------------------------------------------

INSTALL_PROJECT()

if (NOT BUILD_ALGO_ONLY)
  install (DIRECTORY ${ASI_TCL_SCRIPTS} CONFIGURATIONS Release        DESTINATION bin)
  install (DIRECTORY ${ASI_TCL_SCRIPTS} CONFIGURATIONS RelWithDebInfo DESTINATION bini)
  install (DIRECTORY ${ASI_TCL_SCRIPTS} CONFIGURATIONS Debug          DESTINATION bind)
endif()
