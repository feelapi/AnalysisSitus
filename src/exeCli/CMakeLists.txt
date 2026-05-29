project(asiExeCli)

#------------------------------------------------------------------------------
# Configure includes
#------------------------------------------------------------------------------

INCLUDE_EIGEN()

#------------------------------------------------------------------------------
# Create executable
#------------------------------------------------------------------------------

GRAB_SOURCES()

add_executable(${PROJECT_NAME} ${SOURCE_FILES})

# Set WinMain() as an entry point as we need a non-console app.
set_target_properties(${PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE TRUE)

CONFIGURE_EXE_PROTOTYPE()

#------------------------------------------------------------------------------
# Dependencies
#------------------------------------------------------------------------------

LINK_TO(
  asiTcl
  asiAlgo
  asiActiveData
  asiData
  asiVisu
  asiEngine
  asiUI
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

LINK_VTK(
  CommonCore
  CommonDataModel
  ChartsCore
  InfovisLayout
  IOExport
  IOExportGL2PS
  RenderingOpenGL2
  RenderingContextOpenGL2
  RenderingGL2PSOpenGL2 
  ViewsContext2D
  ViewsCore
  ViewsInfovis
)

LINK_QT(
  Core
)

LINK_TBB()

#------------------------------------------------------------------------------
# Installation
#------------------------------------------------------------------------------

INSTALL_TEST()

if (NOT WIN32)
  install (FILES ${CMAKE_BINARY_DIR}/${OS_WITH_BIT}/${COMPILER}/bin/${PROJECT_NAME} DESTINATION bin
           CONFIGURATIONS Release
           PERMISSIONS OWNER_EXECUTE OWNER_WRITE OWNER_READ
                       GROUP_EXECUTE GROUP_READ
                       WORLD_EXECUTE WORLD_READ)

  install (FILES ${CMAKE_BINARY_DIR}/${OS_WITH_BIT}/${COMPILER}/bind/${PROJECT_NAME} DESTINATION bin
           CONFIGURATIONS Debug
           PERMISSIONS OWNER_EXECUTE OWNER_WRITE OWNER_READ
                       GROUP_EXECUTE GROUP_READ
                       WORLD_EXECUTE WORLD_READ)

  install (FILES ${CMAKE_BINARY_DIR}/${OS_WITH_BIT}/${COMPILER}/bini/${PROJECT_NAME} DESTINATION bin
           CONFIGURATIONS RelWithDebInfo
           PERMISSIONS OWNER_EXECUTE OWNER_WRITE OWNER_READ
                       GROUP_EXECUTE GROUP_READ
                       WORLD_EXECUTE WORLD_READ)
endif()
