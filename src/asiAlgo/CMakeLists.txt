project(asiAlgo)

#------------------------------------------------------------------------------
# Configure includes
#------------------------------------------------------------------------------

INCLUDE_EIGEN()
INCLUDE_RAPIDJSON()

#------------------------------------------------------------------------------
# Add target
#------------------------------------------------------------------------------

GRAB_SOURCES()

add_library (${PROJECT_NAME} SHARED ${SOURCE_FILES})

#------------------------------------------------------------------------------
# Dependencies
#------------------------------------------------------------------------------

LINK_TO(
  asiActiveData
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
  TKSTEPBase
  TKSTEPAttr
  TKIGES
  TKXDESTEP
  TKXDEIGES
  TKHLR
  TKFillet
  TKSTL
  TKV3d
  TKOpenGl
)

LINK_MOBIUS(
  mobiusCore
  mobiusPoly
  mobiusBSpl
  mobiusCascade
  mobiusGeom
  mobiusNest
)

LINK_TBB()

if (NOT BUILD_ALGO_ONLY)
  LINK_VTK(
    CommonCore
    CommonDataModel
    CommonExecutionModel
    FiltersCore
    FiltersSources
  )
endif()

#------------------------------------------------------------------------------
# Installation
#------------------------------------------------------------------------------

INSTALL_PROJECT()
