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

LINK_OCCT(
  TKDraw
)

#------------------------------------------------------------------------------
# Installation
#------------------------------------------------------------------------------

INSTALL_PROJECT()

if (NOT BUILD_ALGO_ONLY)
  DEFINE_CONF_SUFFIX()
  install (DIRECTORY ${ASI_TCL_SCRIPTS} DESTINATION "bin${CONF_SUFFIX}")
endif()
