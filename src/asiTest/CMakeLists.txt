project(asiTest)

#------------------------------------------------------------------------------
# Configure includes
#------------------------------------------------------------------------------

INCLUDE_EIGEN()

#------------------------------------------------------------------------------
# Create executable
#------------------------------------------------------------------------------

GRAB_SOURCES()

add_executable(${PROJECT_NAME} ${SOURCE_FILES})

CONFIGURE_EXE_PROTOTYPE()

COPY_RESOURCES_TO_BINARY_DIRS(resources/asiTestDictionary.xml)

#------------------------------------------------------------------------------
# Dependencies
#------------------------------------------------------------------------------

LINK_TO(
  asiAlgo
  asiActiveData
  asiAsm
  asiData
  asiEngine
  asiTestEngine
  asiTcl
  asiUI
  asiVisu
  cmdEngine
  cmdMisc
  cmdTest
)

LINK_MOBIUS(
  mobiusCore
  mobiusPoly
)

LINK_OCCT()

#------------------------------------------------------------------------------
# Installation
#------------------------------------------------------------------------------

INSTALL_TEST()

if (WIN32)
  install (FILES resources/asiTestDictionary.xml CONFIGURATIONS Release        DESTINATION bin/resources)
  install (FILES resources/asiTestDictionary.xml CONFIGURATIONS RelWithDebInfo DESTINATION bini/resources)
  install (FILES resources/asiTestDictionary.xml CONFIGURATIONS Debug          DESTINATION bind/resources)
endif()
