project(asiExe)

#------------------------------------------------------------------------------
# Configure includes
#------------------------------------------------------------------------------

INCLUDE_EIGEN()

#------------------------------------------------------------------------------
# Create executable
#------------------------------------------------------------------------------

GRAB_SOURCES(
  ui/exe_MainWindow.h
)

if (WIN32)
  set (ASITUS_RC_FILE ${CMAKE_CURRENT_SOURCE_DIR}/resources/asitus.rc)
  add_executable(${PROJECT_NAME} ${SOURCE_FILES} ${ASITUS_RC_FILE})
else()
  add_executable(${PROJECT_NAME} ${SOURCE_FILES})
endif()

set (USE_CONSOLE OFF CACHE BOOL "Using of debug console")

if (WIN32 AND MSVC)
  if (USE_CONSOLE)
    set_target_properties(${PROJECT_NAME} PROPERTIES LINK_FLAGS_RELEASE "/SUBSYSTEM:CONSOLE /ENTRY:mainCRTStartup" OUTPUT_NAME "${PROJECT_NAME}")
  else ()
    set_target_properties(${PROJECT_NAME} PROPERTIES LINK_FLAGS_RELEASE "/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup" OUTPUT_NAME "${PROJECT_NAME}")
  endif ()
endif()

CONFIGURE_EXE_PROTOTYPE()

COPY_RESOURCES_TO_BINARY_DIRS(resources/${PROJECT_NAME}Dictionary.xml)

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
  asiTestEngine
  asiUI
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
  RenderingContextOpenGL2 
)

LINK_QT(
  Core
  Widgets
)

LINK_TBB()

#------------------------------------------------------------------------------
# Installation
#------------------------------------------------------------------------------

INSTALL_TEST()

if (NOT WIN32)
  install(FILES "${CMAKE_BINARY_DIR}/${OS_WITH_BIT}/${COMPILER}/bin$<$<CONFIG:Debug>:d>$<$<CONFIG:RelWithDebInfo>:i>/${PROJECT_NAME}"
          DESTINATION "bin$<$<CONFIG:Debug>:d>$<$<CONFIG:RelWithDebInfo>:i>"
          PERMISSIONS OWNER_EXECUTE OWNER_WRITE OWNER_READ
                      GROUP_EXECUTE GROUP_READ
                      WORLD_EXECUTE WORLD_READ)
endif()

install (FILES resources/asitus/icon.ico               CONFIGURATIONS Release DESTINATION bin)
install (FILES resources/${PROJECT_NAME}Dictionary.xml CONFIGURATIONS Release DESTINATION bin/resources)

install (FILES resources/asitus/icon.ico               CONFIGURATIONS RelWithDebInfo DESTINATION bini)
install (FILES resources/${PROJECT_NAME}Dictionary.xml CONFIGURATIONS RelWithDebInfo DESTINATION bini/resources)

install (FILES resources/asitus/icon-debug.ico         CONFIGURATIONS Debug DESTINATION bind RENAME icon.ico )
install (FILES resources/${PROJECT_NAME}Dictionary.xml CONFIGURATIONS Debug DESTINATION bind/resources)

# Linux desktop integration: .desktop file and icon for taskbar/launcher.
# Configure the Exec path to point to the actual install location.
if (NOT WIN32)
  set (ASITUS_DESKTOP_EXEC "${INSTALL_DIR}/bin/${PROJECT_NAME}.sh")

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
