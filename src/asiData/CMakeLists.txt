project(asiData)

#------------------------------------------------------------------------------
# Configure includes
#------------------------------------------------------------------------------

INCLUDE_EIGEN()

#------------------------------------------------------------------------------
# Configure resources
#------------------------------------------------------------------------------

COPY_RESOURCES_TO_BINARY_DIRS(resources/Plugin)
COPY_RESOURCES_TO_BINARY_DIRS(resources/Resources)

#------------------------------------------------------------------------------
# Create library
#------------------------------------------------------------------------------

GRAB_SOURCES()

add_library (${PROJECT_NAME} SHARED ${SOURCE_FILES})

#------------------------------------------------------------------------------
# Dependencies
#------------------------------------------------------------------------------

LINK_TO(
  asiAlgo
  asiActiveData
)

LINK_MOBIUS(
  mobiusCore
  mobiusPoly
)

LINK_OCCT(
  TKernel
  TKMath
  TKBRep
  TKOffset
  TKTopAlgo
  TKG2d
  TKG3d
  TKGeomBase
  TKGeomAlgo
  TKMesh
  TKShHealing
  TKFeat
  TKBool
  TKBO
  TKPrim
  TKBin
  TKBinL
  TKBinXCAF
  TKLCAF
  TKCDF
  TKCAF
  TKXCAF
  TKService
  TKXSBase
  TKSTEP
  TKIGES
  TKXDESTEP
  TKXDEIGES
)

LINK_TBB()

#------------------------------------------------------------------------------
# Installation
#------------------------------------------------------------------------------

INSTALL_PROJECT()

install (FILES resources/Plugin    CONFIGURATIONS Release DESTINATION bin/resources)
install (FILES resources/Resources CONFIGURATIONS Release DESTINATION bin/resources)

install (FILES resources/Plugin    CONFIGURATIONS RelWithDebInfo DESTINATION bini/resources)
install (FILES resources/Resources CONFIGURATIONS RelWithDebInfo DESTINATION bini/resources)

install (FILES resources/Plugin    CONFIGURATIONS Debug DESTINATION bind/resources)
install (FILES resources/Resources CONFIGURATIONS Debug DESTINATION bind/resources)
