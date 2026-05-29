project(cmdMisc)

#------------------------------------------------------------------------------
# Configure includes
#------------------------------------------------------------------------------

INCLUDE_EIGEN()

#------------------------------------------------------------------------------
# Create library
#------------------------------------------------------------------------------

GRAB_SOURCES()

add_library (${PROJECT_NAME} SHARED ${SOURCE_FILES})

#------------------------------------------------------------------------------
# Dependencies
#------------------------------------------------------------------------------

LINK_TO(
  asiTcl
  asiAlgo
  asiActiveData
  asiAsm
  asiData
  asiVisu
  asiEngine
  asiUI
)

LINK_MOBIUS(
  mobiusBSpl
  mobiusCascade
  mobiusCore
  mobiusGeom
  mobiusNest
)

LINK_OCCT()

# Qt for dialogs and stuff.
LINK_QT(
  Core
)

#------------------------------------------------------------------------------
# Installation
#------------------------------------------------------------------------------

INSTALL_PROJECT()
