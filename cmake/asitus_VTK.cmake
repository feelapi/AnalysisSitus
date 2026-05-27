macro (LINK_VTK)
  find_package(VTK REQUIRED COMPONENTS ${ARGN})

  ## VTK
  # Linkage will proceed with headers configuration as well.
  target_link_libraries(${PROJECT_NAME} ${ARGN})

  # Auto initialization of objects factories.
  vtk_module_autoinit(TARGETS ${PROJECT_NAME} MODULES ${ARGN})
endmacro()

add_definitions (-DUSE_VTK)

set(VTK_DIR "" CACHE PATH "Path to VTK cmake config (vtk-9.5 and above)")

if (NOT VTK_DIR)
  ASITUS_FIND_PRODUCT_DIR(${3RDPARTY_DIR} "vtk" VTK_PRODUCT_DIR)

  file(GLOB VTK_SEARCH_RESULT 
      "${3RDPARTY_DIR}/${VTK_PRODUCT_DIR}/lib64/cmake/vtk-*"
      "${3RDPARTY_DIR}/${VTK_PRODUCT_DIR}/lib/cmake/vtk-*"
  )

  if(VTK_SEARCH_RESULT)
      list(GET VTK_SEARCH_RESULT 0 VTK_DETECTED_PATH)
      set(VTK_DIR "${VTK_DETECTED_PATH}" CACHE PATH "Path to VTK cmake config" FORCE)
  else()
      message(FATAL_ERROR "VTK directory not found.")
  endif()
endif()

message(STATUS "VTK dir : ${VTK_DIR}")

find_package(VTK ${VTK_VERSION})

find_package(VTK REQUIRED COMPONENTS CommonCore)

# Retrieve path to VTK dynamic libraries 
get_target_property(VTK_BIN_DIR VTK::CommonCore IMPORTED_LOCATION_RELEASE)

if (VTK_BIN_DIR)
  get_filename_component(3RDPARTY_vtk_DLL_DIR "${VTK_BIN_DIR}" DIRECTORY)

  # VTK installs Release and Debug libraries to the same directory
  set(3RDPARTY_vtk_DLL_DIR_DEBUG "${3RDPARTY_vtk_DLL_DIR}")

  message(STATUS "VTK binaries: ${3RDPARTY_vtk_DLL_DIR}")
  message(STATUS "VTK version : ${VTK_VERSION}")
  
endif()

if (NOT BUILD_ALGO_ONLY)
  set (LIBS "")

  set (COMPONENTS_TO_INSTALL
         CommonCore
         CommonColor
         CommonComputationalGeometry
         CommonDataModel
         CommonExecutionModel
         CommonMath
         CommonTransforms
         CommonMisc
         CommonSystem
         ChartsCore
         DICOMParser
         DomainsChemistry 
         FiltersCore
         FiltersCellGrid
         FiltersExtraction
         FiltersHyperTree
         FiltersHybrid
         FiltersGeneral
         FiltersGeneric
         FiltersGeometry
         FiltersImaging
         FiltersModeling
         FiltersParallel
         FiltersReduction
         FiltersSources
         FiltersStatistics
         FiltersVerdict
         FiltersTemporal
         FiltersTexture
         GUISupportQt
         IOCore
         IOCellGrid
         IOGeometry
         IOExport
         IOExportGL2PS
         IOImage
         IOLegacy
         IOXML
         IOXMLParser
         ImagingCore
         ImagingColor
         ImagingGeneral
         ImagingHybrid
         ImagingSources
         InteractionStyle
         InteractionWidgets
         InfovisCore
         InfovisLayout
         ParallelCore
         ParallelDIY
         RenderingAnnotation
         RenderingCore
         RenderingContext2D
         RenderingContextOpenGL2
         RenderingOpenGL2
         RenderingGL2PSOpenGL2
         RenderingLabel
         RenderingUI
         RenderingFreeType
         RenderingHyperTreeGrid
         RenderingVtkJS
         RenderingSceneGraph
         ViewsCore
         ViewsContext2D
         ViewsInfovis
         vtksys
         gl2ps
         glad
         loguru
         token
         doubleconversion
         png
         zlib
         kissfft
         pugixml
         metaio
         fmt
         tiff
         jpeg
         freetype
         jsoncpp
         lz4
         verdict
         lzma
         expat
         scn)

  foreach (module ${COMPONENTS_TO_INSTALL})
      set (target_name VTK::${module})
      
      if (TARGET ${target_name})
          get_target_property(lib_path ${target_name} IMPORTED_LOCATION_RELEASE)
          get_filename_component(lib_full_name "${lib_path}" NAME)
          
          string(REGEX REPLACE "\\.(dll|so).*$" "" lib_name_clean "${lib_full_name}")

          list(APPEND LIBS "${lib_name_clean}$<$<CONFIG:Debug>:d>")
      endif()
  endforeach()

  ASITUS_INSTALL_3RDPARTY (LIBS "vtk" "" "1")
endif()
