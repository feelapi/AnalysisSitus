# Qt is searched manually first (just determine root)
message (STATUS "Processing Qt 3-rd party")

if (NOT DEFINED ${3RDPARTY_QT_DIR} AND ${3RDPARTY_QT_DIR} STREQUAL "")
  ASITUS_FIND_PRODUCT_DIR ("${3RDPARTY_DIR}" Qt 3RDPARTY_QT_DIR_NAME)

  if (NOT DEFINED ${3RDPARTY_QT_DIR_NAME} AND ${3RDPARTY_QT_DIR_NAME} STREQUAL "")
    set (3RDPARTY_QT_DIR "" CACHE PATH "" FORCE)
    message (ERROR "... Qt root directory was not found")
  endif()

  # Combine directory name with absolute path and show in GUI
  set (3RDPARTY_QT_DIR "${3RDPARTY_DIR}/${3RDPARTY_QT_DIR_NAME}" CACHE PATH "The directory containing Qt" FORCE)
  message (STATUS "... Qt root directory: ${3RDPARTY_QT_DIR}")
endif()

# Now set CMAKE_PREFIX_PATH to point to local Qt installation.
# Without this setting find_package() will not work
set(CMAKE_PREFIX_PATH ${3RDPARTY_QT_DIR})

# Find Qt6
find_package(Qt6 REQUIRED COMPONENTS Widgets Core OpenGLWidgets Network)
#
message (STATUS "... Qt cmake configuration at ${Qt6_DIR}")
find_program(QMAKE_EXECUTABLE NAMES qmake6 qmake HINTS ${QTDIR} ENV QTDIR PATH_SUFFIXES bin)
execute_process(COMMAND ${QMAKE_EXECUTABLE} -query QT_VERSION OUTPUT_VARIABLE QT_VERSION)
string(REGEX REPLACE "\n$" "" QT_VERSION "${QT_VERSION}")
message (STATUS "... Qt version: ${QT_VERSION}")

# Hide specific paths
mark_as_advanced (Qt6Gui_DIR)
mark_as_advanced (Qt6Widgets_DIR)
mark_as_advanced (Qt6Network_DIR)
mark_as_advanced (Qt6Core_DIR)
mark_as_advanced (Qt6_DIR)

#--------------------------------------------------------------------------
# Installation
#--------------------------------------------------------------------------

if (NOT BUILD_ALGO_ONLY)
  if (WIN32)
    message (STATUS "... Qt libraries: ${3RDPARTY_QT_DIR}")

    set(conf_suffix "$<IF:$<CONFIG:Debug>,d,$<IF:$<CONFIG:RelWithDebInfo>,i,>>")

    install (FILES ${3RDPARTY_QT_DIR}/bin/Qt6Core${conf_suffix}.dll          DESTINATION bin${conf_suffix})
    install (FILES ${3RDPARTY_QT_DIR}/bin/Qt6Gui${conf_suffix}.dll           DESTINATION bin${conf_suffix})
    install (FILES ${3RDPARTY_QT_DIR}/bin/Qt6Widgets${conf_suffix}.dll       DESTINATION bin${conf_suffix})
    install (FILES ${3RDPARTY_QT_DIR}/bin/Qt6Svg${conf_suffix}.dll           DESTINATION bin${conf_suffix})
    install (FILES ${3RDPARTY_QT_DIR}/bin/Qt6Network${conf_suffix}.dll       DESTINATION bin${conf_suffix})
    install (FILES ${3RDPARTY_QT_DIR}/bin/Qt6OpenGLWidgets${conf_suffix}.dll DESTINATION bin${conf_suffix})
    install (FILES ${3RDPARTY_QT_DIR}/bin/Qt6OpenGL${conf_suffix}.dll        DESTINATION bin${conf_suffix})

    install (DIRECTORY ${3RDPARTY_QT_DIR}/plugins/imageformats/   CONFIGURATIONS RelWithDebInfo DESTINATION bin${conf_suffix}/imageformats/)
    install (DIRECTORY ${3RDPARTY_QT_DIR}/plugins/platforms/      CONFIGURATIONS RelWithDebInfo DESTINATION bin${conf_suffix}/platforms/)
  endif()
endif()

macro (LINK_QT)
  foreach(arg ${ARGN})
    target_link_libraries(${PROJECT_NAME} Qt6::${arg})
  endforeach()
endmacro()
