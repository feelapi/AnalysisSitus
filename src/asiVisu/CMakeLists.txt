project(asiVisu)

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
  asiAlgo
  asiActiveData
  asiData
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

LINK_MOBIUS(
  mobiusCore
  mobiusPoly
)

LINK_VTK(
  CommonCore
  CommonColor
  CommonDataModel
  CommonExecutionModel
  CommonMath
  CommonTransforms
  CommonMisc
  FiltersCore
  FiltersGeneral
  FiltersSources
  FiltersGeometry
  FiltersParallel
  FiltersExtraction
  FiltersModeling
  GUISupportQt
  IOCore
  IOImage
  ImagingCore
  InteractionStyle
  InteractionWidgets
  RenderingAnnotation
  RenderingCore
  RenderingOpenGL2
  RenderingLabel
  RenderingFreeType
)

LINK_QT(
  Core
  Widgets
  OpenGLWidgets
)

LINK_TBB()

if (WIN32)
  target_link_libraries(${PROJECT_NAME} opengl32)
elseif (APPLE)
  target_link_libraries(${PROJECT_NAME} "-framework OpenGL")
else()
  target_link_libraries(${PROJECT_NAME} EGL GL)
endif()

#------------------------------------------------------------------------------
# Installation
#------------------------------------------------------------------------------

INSTALL_PROJECT()
