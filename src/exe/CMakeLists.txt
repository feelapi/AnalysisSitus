project(asiExe)

#------------------------------------------------------------------------------
# Common
#------------------------------------------------------------------------------

set (H_FILES
  exe_GenerateDocs.h
  exe_InjectLinks.h
  exe_InjectLinksDict.h
  exe_Keywords.h
)
set (CPP_FILES
  exe_GenerateDocs.cpp
  exe_InjectLinks.cpp
  exe_Main.cpp
)

#------------------------------------------------------------------------------
# UI
#------------------------------------------------------------------------------

set (ui_H_FILES
  ui/exe_CommonFacilities.h
)
set (ui_H_UI_FILES
  ui/exe_MainWindow.h
)
set (ui_CPP_FILES
  ui/exe_CommonFacilities.cpp
  ui/exe_MainWindow.cpp
)

#------------------------------------------------------------------------------
set (OCCT_LIB_FILES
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
#------------------------------------------------------------------------------
find_package(VTK REQUIRED COMPONENTS 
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
  RenderingContextOpenGL2 
)

#------------------------------------------------------------------------------
# Add sources
#------------------------------------------------------------------------------

foreach (FILE ${H_FILES})
  set (src_files ${src_files} ${FILE})
  source_group ("Header Files" FILES "${FILE}")
endforeach (FILE)

foreach (FILE ${CPP_FILES})
  set (src_files ${src_files} ${FILE})
  source_group ("Source Files" FILES "${FILE}")
endforeach (FILE)

foreach (FILE ${ui_H_FILES})
  set (src_files ${src_files} ${FILE})
  source_group ("Header Files\\UI" FILES "${FILE}")
endforeach (FILE)

foreach (FILE ${ui_H_UI_FILES})
  set (src_files ${src_files} ${FILE})
  #
  unset (MOC_FILE)
  qt_wrap_cpp(MOC_FILE ${FILE})
  message (STATUS "... Info: next MOC file ${MOC_FILE}")
  set (ui_moc_files ${ui_moc_files} ${MOC_FILE})
  #
  source_group ("Generated" FILES "${MOC_FILE}")
  source_group ("Header Files\\UI" FILES "${FILE}")
endforeach (FILE)

foreach (FILE ${ui_CPP_FILES})
  set (src_files ${src_files} ${FILE})
  source_group ("Source Files\\UI" FILES "${FILE}")
endforeach (FILE)

#------------------------------------------------------------------------------
# Resources
#------------------------------------------------------------------------------

source_group ("Resources" FILES resources/asiExeDictionary.xml)

#------------------------------------------------------------------------------
# Configure includes
#------------------------------------------------------------------------------

# Create include variable
set (exe_include_dir_loc "${CMAKE_CURRENT_SOURCE_DIR};\
  ${CMAKE_CURRENT_SOURCE_DIR}/ui;")
#
set (exe_include_dir ${exe_include_dir_loc} PARENT_SCOPE)

include_directories ( SYSTEM
                      ${exe_include_dir_loc}
                      ${asiActiveData_include_dir}
                      ${asiTcl_include_dir}
                      ${asiAlgo_include_dir}
                      ${asiData_include_dir}
                      ${asiVisu_include_dir}
                      ${asiEngine_include_dir}
                      ${asiUI_include_dir}
                      ${asiTestEngine_include_dir}
                      ${3RDPARTY_OCCT_INCLUDE_DIR}
                      ${3RDPARTY_EIGEN_DIR}
                      ${3RDPARTY_tbb_INCLUDE_DIR} )

if (USE_MOBIUS)
  include_directories(SYSTEM ${3RDPARTY_mobius_INCLUDE_DIR})
endif()

COPY_RESOURCES_TO_BINARY_DIRS(resources/asiExeDictionary.xml)

#------------------------------------------------------------------------------
# Qt resources
#------------------------------------------------------------------------------

qt_add_resources(RCC_FILE resources/style.qrc)
source_group ("Resources" FILES resources/style.qrc)
source_group ("Generated" FILES "${RCC_FILE}")

#------------------------------------------------------------------------------
# Create executable
#------------------------------------------------------------------------------

if (WIN32)
  set (ASITUS_RC_FILE ${CMAKE_CURRENT_SOURCE_DIR}/resources/asitus.rc)
  add_executable(asiExe ${ui_moc_files} ${src_files} ${RCC_FILE} resources/asiExeDictionary.xml ${ASITUS_RC_FILE})
else()
  add_executable(asiExe ${ui_moc_files} ${src_files} ${RCC_FILE} resources/asiExeDictionary.xml)
endif()

set (USE_CONSOLE OFF CACHE BOOL "Using of debug console")
if (WIN32 AND MSVC)
  if (USE_CONSOLE)
    set_target_properties(asiExe PROPERTIES LINK_FLAGS_RELEASE "/SUBSYSTEM:CONSOLE /ENTRY:mainCRTStartup" OUTPUT_NAME "asiExe")
  else ()
    set_target_properties(asiExe PROPERTIES LINK_FLAGS_RELEASE "/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup" OUTPUT_NAME "asiExe")
  endif ()
endif()

#------------------------------------------------------------------------------
# Configure template
#------------------------------------------------------------------------------

set (X_COMPILER_BITNESS "x${COMPILER_BITNESS}")

configure_file(${CMAKE_SOURCE_DIR}/cmake/templates/exePROTOTYPE.vcxproj.user.in
               ${asiExe_BINARY_DIR}/asiExe.vcxproj.user @ONLY)

#------------------------------------------------------------------------------
# Dependencies
#------------------------------------------------------------------------------

target_link_libraries(asiExe Qt6::Core Qt6::Widgets)

target_link_libraries(asiExe asiTcl asiAlgo asiData asiVisu asiEngine asiTestEngine asiUI)

if (3RDPARTY_tbb_LIBRARY_DIR_DEBUG)
  link_directories(${3RDPARTY_tbb_LIBRARY_DIR_DEBUG})
else()
  link_directories(${3RDPARTY_tbb_LIBRARY_DIR})
endif()

foreach (LIB_FILE ${OCCT_LIB_FILES})
  if (WIN32)
    set (LIB_FILENAME "${LIB_FILE}${CMAKE_STATIC_LIBRARY_SUFFIX}")
  else()
    set (LIB_FILENAME "lib${LIB_FILE}${CMAKE_SHARED_LIBRARY_SUFFIX}")
  endif()

  if (3RDPARTY_OCCT_LIBRARY_DIR_DEBUG AND EXISTS "${3RDPARTY_OCCT_LIBRARY_DIR_DEBUG}/${LIB_FILENAME}")
    target_link_libraries (asiExe debug ${3RDPARTY_OCCT_LIBRARY_DIR_DEBUG}/${LIB_FILENAME})
    target_link_libraries (asiExe optimized ${3RDPARTY_OCCT_LIBRARY_DIR}/${LIB_FILENAME})
  else()
    target_link_libraries (asiExe ${3RDPARTY_OCCT_LIBRARY_DIR}/${LIB_FILENAME})
  endif()
endforeach()

## VTK
# Linkage will proceed with headers configuration as well.
target_link_libraries(${PROJECT_NAME} ${VTK_LIBRARIES})

# Auto initialization of objects factories.
vtk_module_autoinit(TARGETS ${PROJECT_NAME} MODULES ${VTK_LIBRARIES})

#------------------------------------------------------------------------------
# Installation of Analysis Situs as a software
#------------------------------------------------------------------------------

if (WIN32)
  install(TARGETS ${PROJECT_NAME}
          RUNTIME DESTINATION "bin$<$<CONFIG:Debug>:d>$<$<CONFIG:RelWithDebInfo>:i>"
          LIBRARY DESTINATION "bin$<$<CONFIG:Debug>:d>$<$<CONFIG:RelWithDebInfo>:i>"
          COMPONENT Runtime)
else()
  install(FILES "${CMAKE_BINARY_DIR}/${OS_WITH_BIT}/${COMPILER}/bin$<$<CONFIG:Debug>:d>$<$<CONFIG:RelWithDebInfo>:i>/asiExe"
          DESTINATION "bin$<$<CONFIG:Debug>:d>$<$<CONFIG:RelWithDebInfo>:i>"
          PERMISSIONS OWNER_EXECUTE OWNER_WRITE OWNER_READ
                      GROUP_EXECUTE GROUP_READ
                      WORLD_EXECUTE WORLD_READ)

  install(FILES "${CMAKE_SOURCE_DIR}/asiExe.sh"
          DESTINATION "bin$<$<CONFIG:Debug>:d>$<$<CONFIG:RelWithDebInfo>:i>"
          PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE
                      GROUP_READ GROUP_EXECUTE
                      WORLD_READ WORLD_EXECUTE)

  install(FILES "${CMAKE_SOURCE_DIR}/asiExeOffscreen.sh"
          DESTINATION "bin$<$<CONFIG:Debug>:d>$<$<CONFIG:RelWithDebInfo>:i>"
          PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE
                      GROUP_READ GROUP_EXECUTE
                      WORLD_READ WORLD_EXECUTE)
endif()

install (FILES resources/asitus/icon.ico CONFIGURATIONS Release DESTINATION bin)
install (FILES resources/asiExeDictionary.xml CONFIGURATIONS Release DESTINATION bin/resources)

install (FILES resources/asitus/icon.ico CONFIGURATIONS RelWithDebInfo DESTINATION bini)
install (FILES resources/asiExeDictionary.xml CONFIGURATIONS RelWithDebInfo DESTINATION bini/resources)

install (FILES resources/asitus/icon-debug.ico RENAME icon.ico CONFIGURATIONS Debug DESTINATION bind)
install (FILES resources/asiExeDictionary.xml CONFIGURATIONS Debug DESTINATION bind/resources)

# Linux desktop integration: .desktop file and icon for taskbar/launcher.
# Configure the Exec path to point to the actual install location.
if (NOT WIN32)
  set (ASITUS_DESKTOP_EXEC "${INSTALL_DIR}/bin/asiExe.sh")
  configure_file (${CMAKE_SOURCE_DIR}/docs/AppImage/situs.desktop.in
                  ${CMAKE_BINARY_DIR}/analysissitus.desktop
                  @ONLY)

  install (FILES ${CMAKE_BINARY_DIR}/analysissitus.desktop
           DESTINATION share/applications)

  if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    install (FILES resources/asitus/asitus_large_icon_debug.svg
             RENAME analysissitus.svg
             DESTINATION share/icons/hicolor/scalable/apps)
    install (FILES resources/asitus/asitus-debug_icon_256x256.png
             RENAME analysissitus.png
             DESTINATION share/icons/hicolor/256x256/apps)
  else()
    install (FILES resources/asitus/asitus_large_icon.svg
             RENAME analysissitus.svg
             DESTINATION share/icons/hicolor/scalable/apps)
    install (FILES resources/asitus/asitus_icon_256x256.png
             RENAME analysissitus.png
             DESTINATION share/icons/hicolor/256x256/apps)
  endif()

  # On Wayland, GNOME resolves taskbar icons by matching the window's app_id
  # to a .desktop file in standard XDG data directories. Symlink into
  # ~/.local/share/ so the icon is found regardless of the install prefix.
  install (CODE "
    set (_xdg_data_home \"\$ENV{HOME}/.local/share\")
    set (_src_desktop \"${INSTALL_DIR}/share/applications/analysissitus.desktop\")
    set (_src_svg \"${INSTALL_DIR}/share/icons/hicolor/scalable/apps/analysissitus.svg\")
    set (_src_png \"${INSTALL_DIR}/share/icons/hicolor/256x256/apps/analysissitus.png\")

    file (MAKE_DIRECTORY \"\${_xdg_data_home}/applications\")
    file (MAKE_DIRECTORY \"\${_xdg_data_home}/icons/hicolor/scalable/apps\")
    file (MAKE_DIRECTORY \"\${_xdg_data_home}/icons/hicolor/256x256/apps\")

    file (CREATE_LINK \"\${_src_desktop}\"
          \"\${_xdg_data_home}/applications/analysissitus.desktop\" SYMBOLIC)
    file (CREATE_LINK \"\${_src_svg}\"
          \"\${_xdg_data_home}/icons/hicolor/scalable/apps/analysissitus.svg\" SYMBOLIC)
    file (CREATE_LINK \"\${_src_png}\"
          \"\${_xdg_data_home}/icons/hicolor/256x256/apps/analysissitus.png\" SYMBOLIC)

    message (STATUS \"Symlinked desktop integration files into \${_xdg_data_home}\")
  ")
endif()
