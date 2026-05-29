# Useful macro

#-------------------------------------------------------------------------------
# Name:    LINK_PROJECT_TO_LIBRARIES_SET
# Purpose: links target with name equal to "PROJECT_NAME" to set of libraries "LIBRARIES"
#          It is possible to use optional arguments:
#          4 LIBRARY_NAME_DEBUG_SUFFIX  - adds suffix for debug libraries names only ("" by default)
#          5 LIBRARY_NAME_COMMON_SUFFIX - adds suffix for all libraries names        ("" by default)
#          6 LINKAGE_OPTION             - advanced keywords for CMake command 'target_link_libraries'
#                                         The PUBLIC, PRIVATE and INTERFACE keywords can be used to
#                                         specify both the link dependencies and the link interface
#                                         in one command (not used by default)
#---------------------------------------------------------------------------------------------------
macro (LINK_PROJECT_TO_LIBRARIES_SET PROJECT_NAME LIBRARY_VARIABLE_NAME LIBRARIES)
  set (LIBRARY_NAME_DEBUG_SUFFIX "")
  set (LIBRARY_NAME_COMMON_SUFFIX "")
  set (LINKAGE_OPTION "")
  if ( ${ARGC} EQUAL 4 OR ${ARGC} GREATER 4 )
    set (LIBRARY_NAME_DEBUG_SUFFIX "${ARGV3}")
  endif()
  if ( ${ARGC} EQUAL 5 OR ${ARGC} GREATER 5 )
    set (LIBRARY_NAME_COMMON_SUFFIX "${ARGV4}")
  endif()
  if ( ${ARGC} EQUAL 6 )
    set (LINKAGE_OPTION "${ARGV5}")
  endif()

  foreach (LIB_FILE ${${LIBRARIES}})
    if (WIN32)
      set (LIB_FILENAME "${LIB_FILE}${LIBRARY_NAME_COMMON_SUFFIX}${CMAKE_STATIC_LIBRARY_SUFFIX}")
      set (LIB_FILENAME_D "${LIB_FILE}${LIBRARY_NAME_DEBUG_SUFFIX}${LIBRARY_NAME_COMMON_SUFFIX}${CMAKE_STATIC_LIBRARY_SUFFIX}")
    else()
      set (LIB_FILENAME "lib${LIB_FILE}${LIBRARY_NAME_COMMON_SUFFIX}${CMAKE_SHARED_LIBRARY_SUFFIX}")
      set (LIB_FILENAME_D "${LIB_FILE}${LIBRARY_NAME_DEBUG_SUFFIX}${LIBRARY_NAME_COMMON_SUFFIX}${CMAKE_SHARED_LIBRARY_SUFFIX}")
    endif()

    set (DEBUG_DIR "${${LIBRARY_VARIABLE_NAME}}")
    if (${LIBRARY_VARIABLE_NAME}_DEBUG AND EXISTS "${${LIBRARY_VARIABLE_NAME}_DEBUG}/${LIB_FILENAME_D}")
      set (DEBUG_DIR "${${LIBRARY_VARIABLE_NAME}_DEBUG}")
    endif()

    target_link_libraries (${PROJECT_NAME} ${LINKAGE_OPTION} debug     ${DEBUG_DIR}/${LIB_FILENAME_D})
    target_link_libraries (${PROJECT_NAME} ${LINKAGE_OPTION} optimized ${${LIBRARY_VARIABLE_NAME}}/${LIB_FILENAME})
  endforeach()
endmacro()

#-------------------------------------------------------------------------------
# Name:    COPY_RESOURCES_TO_BINARY_DIRS
# Purpose: Copies resource files to all binary directories - bin, bind, bini
#-------------------------------------------------------------------------------
macro (COPY_RESOURCES_TO_BINARY_DIRS RESOURCE_FILEPATH)
  message (STATUS "... Copying resource file ${PROJECT_SOURCE_DIR}/${RESOURCE_FILEPATH}")

  # $(OutDir) is a Visual Studio generator macro; only valid for MSVC.
  if ( MSVC AND TARGET ${PROJECT_NAME} )
    add_custom_command( TARGET ${PROJECT_NAME}
                        POST_BUILD
                        COMMENT "Updating resource-file '${RESOURCE_FILEPATH}'"
                        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PROJECT_SOURCE_DIR}/${RESOURCE_FILEPATH}" "\$(OutDir)/${RESOURCE_FILEPATH}" )
  endif()

  foreach(CONF "RELEASE" "RELWITHDEBINFO" "DEBUG")
    file (COPY "${RESOURCE_FILEPATH}" DESTINATION "${CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CONF}}/resources")
  endforeach()
endmacro()

#-------------------------------------------------------------------------------
# Name:    ASITUS_MAKE_PLATFORM_SHORT_NAME
# Purpose: initializes PLATFORM variable with a relevant value
#-------------------------------------------------------------------------------
macro (ASITUS_MAKE_PLATFORM_SHORT_NAME)
  if (MSVC)
    set (PLATFORM win)
  else()
    set (PLATFORM lin)
  endif()
endmacro()

#-------------------------------------------------------------------------------
# Name:    ASITUS_MAKE_COMPILER_SHORT_NAME
# Purpose: initializes COMPILER variable with a relevant value
#-------------------------------------------------------------------------------
macro (ASITUS_MAKE_COMPILER_SHORT_NAME)
  if (MSVC)
    if (MSVC70)
      set (COMPILER vc7)
    elseif (MSVC80)
      set (COMPILER vc8)
    elseif (MSVC90)
      set (COMPILER vc9)
    elseif (MSVC10)
      set (COMPILER vc10)
    elseif (MSVC11)
      set (COMPILER vc11)
    elseif (MSVC12)
      set (COMPILER vc12)
    elseif (MSVC14)
      set (COMPILER vc14)
    endif()
  elseif (DEFINED CMAKE_COMPILER_IS_GNUCC)
    set (COMPILER gcc)
  elseif (DEFINED CMAKE_COMPILER_IS_GNUCXX)
    set (COMPILER gxx)
  elseif ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
    set (COMPILER clang)
  elseif ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Intel")
    set (COMPILER icc)
  else()
    set (COMPILER ${CMAKE_GENERATOR})
    string (REGEX REPLACE " " "" COMPILER ${COMPILER})
  endif()
endmacro()

#-------------------------------------------------------------------------------
# Name:    ASITUS_MAKE_COMPILER_BITNESS
# Purpose: initializes COMPILER_BITNESS variable with a relevant value
#-------------------------------------------------------------------------------
macro (ASITUS_MAKE_COMPILER_BITNESS)
  math (EXPR COMPILER_BITNESS "32 + 32*(${CMAKE_SIZEOF_VOID_P}/8)")
endmacro()

#-------------------------------------------------------------------------------
# Name:    GENERATE_3RDPARTY_DEBUG_VARIABLES
# Purpose: Creates internal cache variables for 3rd-party debug directories
#          It is possible to use optional 3rd argument - LINUX_PREFIX
#          It is equal to "" by default
#-------------------------------------------------------------------------------
macro (GENERATE_3RDPARTY_DEBUG_VARIABLES 3RDPARTY_NAME 3RDPARTY_LIBRARY_NAME)
  set (LINUX_PREFIX "")
  if ( ${ARGC} EQUAL 3)
    set (LINUX_PREFIX "${ARGV2}")
  endif()

  if (3RDPARTY_${3RDPARTY_NAME}_LIBRARY_DIR)
    string (REPLACE lib libd 3RDPARTY_${3RDPARTY_NAME}_LIBRARY_DIR_DEBUG ${3RDPARTY_${3RDPARTY_NAME}_LIBRARY_DIR})
    if (3RDPARTY_${3RDPARTY_NAME}_LIBRARY_DIR_DEBUG AND EXISTS "${3RDPARTY_${3RDPARTY_NAME}_LIBRARY_DIR_DEBUG}")
      if (WIN32)
        if (NOT EXISTS "${3RDPARTY_${3RDPARTY_NAME}_LIBRARY_DIR_DEBUG}/${3RDPARTY_LIBRARY_NAME}.lib")
          set (3RDPARTY_${3RDPARTY_NAME}_LIBRARY_DIR_DEBUG "" CACHE INTERNAL "" FORCE)
        endif()
      else()
        if (NOT EXISTS "${3RDPARTY_${3RDPARTY_NAME}_LIBRARY_DIR_DEBUG}/${LINUX_PREFIX}${3RDPARTY_LIBRARY_NAME}.so")
          set (3RDPARTY_${3RDPARTY_NAME}_LIBRARY_DIR_DEBUG "" CACHE INTERNAL "" FORCE)
        endif()
      endif()
    endif()
  endif()

  if (WIN32 AND 3RDPARTY_${3RDPARTY_NAME}_DLL_DIR)
    string (REPLACE bin bind 3RDPARTY_${3RDPARTY_NAME}_DLL_DIR_DEBUG ${3RDPARTY_${3RDPARTY_NAME}_DLL_DIR})
    if (3RDPARTY_${3RDPARTY_NAME}_DLL_DIR_DEBUG AND EXISTS "${3RDPARTY_${3RDPARTY_NAME}_DLL_DIR_DEBUG}")
      if (NOT EXISTS "${3RDPARTY_${3RDPARTY_NAME}_DLL_DIR_DEBUG}/${3RDPARTY_LIBRARY_NAME}.dll")
        set (3RDPARTY_${3RDPARTY_NAME}_DLL_DIR_DEBUG "" CACHE INTERNAL "" FORCE)
      endif()
    endif()
  endif()
endmacro()

#-------------------------------------------------------------------------------
# Name:    ASITUS_UNSET
# Purpose: Unsets variable if it is defined
#-------------------------------------------------------------------------------
macro (ASITUS_UNSET VARNAME)
  if (DEFINED ${VARNAME})
    unset (${VARNAME} CACHE)
  endif()
endmacro()

#-------------------------------------------------------------------------------
# Name:    ASITUS_DEFINE_CSHARP_LIBRARY
# Purpose: Defines C# library which implements methods for corresponding methods
#          from C++ wrapper library.
#-------------------------------------------------------------------------------
macro (ASITUS_DEFINE_CSHARP_LIBRARY WRAPPER_NAME)

  file(GLOB files "${CMAKE_CURRENT_LIST_DIR}/*.cs")
  foreach(file ${files})
    list(APPEND CS_FILES ${file})
  endforeach()

  if (WIN32)
    enable_language( CSharp )

    add_library(${PROJECT_NAME} SHARED ${CS_FILES})

    target_link_libraries( ${PROJECT_NAME} "${WRAPPER_NAME}" )

    set_property(TARGET ${PROJECT_NAME} PROPERTY VS_DOTNET_TARGET_FRAMEWORK_VERSION "${CSHARP_FRAMEWORK_VERSION}")

    if (NOT BUILD_ALGO_ONLY)
      install (TARGETS ${PROJECT_NAME} CONFIGURATIONS Release        RUNTIME DESTINATION bin  LIBRARY DESTINATION bin  COMPONENT Runtime)
      install (TARGETS ${PROJECT_NAME} CONFIGURATIONS RelWithDebInfo RUNTIME DESTINATION bini LIBRARY DESTINATION bini COMPONENT Runtime)
      install (TARGETS ${PROJECT_NAME} CONFIGURATIONS Debug          RUNTIME DESTINATION bind LIBRARY DESTINATION bind COMPONENT Runtime)
    endif()

    install (TARGETS ${PROJECT_NAME}
             CONFIGURATIONS Release
             RUNTIME DESTINATION ${SDK_INSTALL_SUBDIR}bin COMPONENT Runtime
             LIBRARY DESTINATION ${SDK_INSTALL_SUBDIR}lib COMPONENT Library)

    install (TARGETS ${PROJECT_NAME}
             CONFIGURATIONS RelWithDebInfo
             RUNTIME DESTINATION ${SDK_INSTALL_SUBDIR}bini COMPONENT Runtime
             LIBRARY DESTINATION ${SDK_INSTALL_SUBDIR}libi COMPONENT Library)

    install (TARGETS ${PROJECT_NAME}
             CONFIGURATIONS Debug
             RUNTIME DESTINATION ${SDK_INSTALL_SUBDIR}bind COMPONENT Runtime
             LIBRARY DESTINATION ${SDK_INSTALL_SUBDIR}libd COMPONENT Library)
  else()
    configure_file("${CMAKE_SOURCE_DIR}/cmake/templates/csharpLib.csproj.in" "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.csproj")

    set (OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.dll")

    # Post build event: use DOTNET to build the library.
    add_custom_command( OUTPUT "${OUTPUT}"
                        COMMAND dotnet build -o .
                        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
                        DEPENDS ${CS_FILES}
                        COMMENT "Building DOTNET project ${PROJECT_NAME}" )

    add_custom_target( ${PROJECT_NAME} ALL DEPENDS "${OUTPUT}" )

    if (NOT BUILD_ALGO_ONLY)
      # Install library.
      install (FILES "${OUTPUT}" CONFIGURATIONS Release        DESTINATION bin)
      install (FILES "${OUTPUT}" CONFIGURATIONS RelWithDebInfo DESTINATION bini)
      install (FILES "${OUTPUT}" CONFIGURATIONS Debug          DESTINATION bind)
    endif()

    # Install to SDK.
    install (FILES "${OUTPUT}" CONFIGURATIONS Release        DESTINATION ${SDK_INSTALL_SUBDIR}bin)
    install (FILES "${OUTPUT}" CONFIGURATIONS RelWithDebInfo DESTINATION ${SDK_INSTALL_SUBDIR}bini)
    install (FILES "${OUTPUT}" CONFIGURATIONS Debug          DESTINATION ${SDK_INSTALL_SUBDIR}bind)
  endif()
endmacro()

#-------------------------------------------------------------------------------
# Name:    ASITUS_DEFINE_CSHARP_SAMPLE_EXECUTABLE
# Purpose: Defines C# executable which uses implemented in corresponding C# library methods.
#-------------------------------------------------------------------------------
macro (ASITUS_DEFINE_CSHARP_SAMPLE_EXECUTABLE LIB_NAME)
  set (CS_FILES "${PROJECT_NAME}.cs")

  if (WIN32)
    enable_language( CSharp )

    add_executable( ${PROJECT_NAME} ${CS_FILES} )

    target_link_libraries( ${PROJECT_NAME} "${LIB_NAME}" )

    set_property(TARGET ${PROJECT_NAME} PROPERTY VS_DOTNET_TARGET_FRAMEWORK_VERSION "${CSHARP_FRAMEWORK_VERSION}")

    if (NOT BUILD_ALGO_ONLY)
      install (TARGETS ${PROJECT_NAME} CONFIGURATIONS Release        RUNTIME DESTINATION bin  LIBRARY DESTINATION bin  COMPONENT Runtime)
      install (TARGETS ${PROJECT_NAME} CONFIGURATIONS RelWithDebInfo RUNTIME DESTINATION bini LIBRARY DESTINATION bini COMPONENT Runtime)
      install (TARGETS ${PROJECT_NAME} CONFIGURATIONS Debug          RUNTIME DESTINATION bind LIBRARY DESTINATION bind COMPONENT Runtime)
    endif()
  else()
    # For configure_file.
    set (LIB_NAME "${LIB_NAME}")

    configure_file("${CMAKE_SOURCE_DIR}/cmake/templates/csharpExe.csproj.in" "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.csproj")
    configure_file("${CMAKE_SOURCE_DIR}/cmake/templates/dotnet-run.sh.in"    "${CMAKE_CURRENT_BINARY_DIR}/dotnet-run-${PROJECT_NAME}.sh")

    set (OUTPUT      "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.dll")
    set (OUTPUT_EXE  "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}")
    set (OUTPUT_JSON "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.runtimeconfig.json")

    # Post build event: use DOTNET to build the executable.
    add_custom_command( OUTPUT "${OUTPUT}"
                        COMMAND dotnet build -o .
                        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
                        DEPENDS ${CS_FILES}
                        COMMENT "Building DOTNET project ${PROJECT_NAME}" )

    add_custom_target( ${PROJECT_NAME} ALL DEPENDS "${OUTPUT}" )

    if (NOT BUILD_ALGO_ONLY)
      # Install dll and json files.
      install (FILES "${OUTPUT}" "${OUTPUT_JSON}" CONFIGURATIONS Release        DESTINATION bin)
      install (FILES "${OUTPUT}" "${OUTPUT_JSON}" CONFIGURATIONS RelWithDebInfo DESTINATION bini)
      install (FILES "${OUTPUT}" "${OUTPUT_JSON}" CONFIGURATIONS Debug          DESTINATION bind)

      # Install executable.
      install (FILES "${OUTPUT_EXE}" CONFIGURATIONS Release        DESTINATION bin  PERMISSIONS OWNER_EXECUTE GROUP_EXECUTE WORLD_EXECUTE)
      install (FILES "${OUTPUT_EXE}" CONFIGURATIONS RelWithDebInfo DESTINATION bini PERMISSIONS OWNER_EXECUTE GROUP_EXECUTE WORLD_EXECUTE)
      install (FILES "${OUTPUT_EXE}" CONFIGURATIONS Debug          DESTINATION bind PERMISSIONS OWNER_EXECUTE GROUP_EXECUTE WORLD_EXECUTE)
    endif()
  endif()
endmacro()

#-------------------------------------------------------------------------------
# Name:    GRAB_SOURCES_AUX
# Purpose: Collects files for the current source directory using the passed extension.
#-------------------------------------------------------------------------------
macro (GRAB_SOURCES_AUX EXTENSION SOURCE_GROUP_NAME)
  file (GLOB_RECURSE SRC_FILES LIST_DIRECTORIES false RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/*${EXTENSION}")

  foreach (SRC_FILE ${SRC_FILES})
    get_filename_component(LAST_EXT "${SRC_FILE}" LAST_EXT )
    get_filename_component(FOLDER   "${SRC_FILE}" DIRECTORY)

    if ( LAST_EXT  STREQUAL "${EXTENSION}" )
      set (SUB_FOLDER_HOLDER "${FOLDER}")

      # Handle folders with specific names:
      if ( NOT SUB_FOLDER_HOLDER STREQUAL "" )

        if ( SUB_FOLDER_HOLDER STREQUAL "api" )
          set (SUB_FOLDER_HOLDER "API")
        elseif ( SUB_FOLDER_HOLDER STREQUAL "algo" )
          set (SUB_FOLDER_HOLDER "Algorithms")
        elseif ( SUB_FOLDER_HOLDER STREQUAL "algo2d" )
          set (SUB_FOLDER_HOLDER "Algorithms 2d")
        elseif ( SUB_FOLDER_HOLDER STREQUAL "algo3d" )
          set (SUB_FOLDER_HOLDER "Algorithms 3d")
        elseif ( SUB_FOLDER_HOLDER STREQUAL "ui" )
          set (SUB_FOLDER_HOLDER "UI")
        endif()

        ASITUS_CAPITALIZE_FIRST( SUB_FOLDER_HOLDER )
        set (SUB_FOLDER_HOLDER "/${SUB_FOLDER_HOLDER}")

      endif()

      source_group ("${SOURCE_GROUP_NAME}${SUB_FOLDER_HOLDER}" FILES "${SRC_FILE}")

      list(APPEND SOURCE_FILES "${SRC_FILE}")

      if ( LAST_EXT  STREQUAL ".qrc" )
        set(RCC_FILE)

        qt_add_resources(RCC_FILE "${SRC_FILE}")

        source_group ("Generated" FILES "${RCC_FILE}")
      endif()
    endif()

    if (NOT "${FOLDER}" IN_LIST SUB_FOLDERS)
      list(APPEND SUB_FOLDERS "${FOLDER}")
    endif()
  endforeach()
endmacro()

#-------------------------------------------------------------------------------
# Name:    GRAB_SOURCES
# Purpose: Collects source and header file for the current source directory.
#-------------------------------------------------------------------------------
macro (GRAB_SOURCES)
  set (SUB_FOLDERS)
  set (SOURCE_FILES)

  GRAB_SOURCES_AUX( ".h"    "Header Files" )
  GRAB_SOURCES_AUX( ".h.in" "Header Files" )
  GRAB_SOURCES_AUX( ".hxx"  "Header Files" )
  GRAB_SOURCES_AUX( ".lxx"  "Header Files" )
  GRAB_SOURCES_AUX( ".cpp"  "Source Files" )
  GRAB_SOURCES_AUX( ".cxx"  "Source Files" )
  GRAB_SOURCES_AUX( ".xml"  "" )
  GRAB_SOURCES_AUX( ".qrc"  "" )

  list (APPEND INCLUDE_DIRS_LIST "${CMAKE_CURRENT_SOURCE_DIR}")

  foreach (SUB_FOLDER ${SUB_FOLDERS})
    list (APPEND INCLUDE_DIRS_LIST "${CMAKE_CURRENT_SOURCE_DIR}/${SUB_FOLDER}")
  endforeach()

  include_directories( "${INCLUDE_DIRS_LIST}" )

  set (${PROJECT_NAME}_include_dir ${INCLUDE_DIRS_LIST} PARENT_SCOPE)

  foreach (UI_FILE ${ARGN})
    if (NOT "${UI_FILE}" IN_LIST SOURCE_FILES)
      list(APPEND SOURCE_FILES "${UI_FILE}")
    endif()

    unset (MOC_FILE)
    qt_wrap_cpp(MOC_FILE ${UI_FILE})

    message (STATUS "... Info: next MOC file ${MOC_FILE}")
    list(APPEND SOURCE_FILES "${MOC_FILE}")

    source_group ("Generated" FILES "${MOC_FILE}")
  endforeach (UI_FILE)

  set (HEADERS_TO_INSTALL ${SOURCE_FILES})
  list(FILTER HEADERS_TO_INSTALL INCLUDE REGEX ".*\.h")
endmacro()

#-------------------------------------------------------------------------------
# Name:    INSTALL_PROJECT_RUNTIME
# Purpose: Installs current project's runtime output files.
#-------------------------------------------------------------------------------
macro (INSTALL_PROJECT_AS_PLUGIN)
  if (MSVC)
    install (FILES $<TARGET_PDB_FILE:${PROJECT_NAME}> DESTINATION bini/asi-plugins CONFIGURATIONS RelWithDebInfo)
    install (FILES $<TARGET_PDB_FILE:${PROJECT_NAME}> DESTINATION bind/asi-plugins CONFIGURATIONS Debug)
  endif()

  install (TARGETS ${PROJECT_NAME} CONFIGURATIONS Release        RUNTIME DESTINATION bin/asi-plugins  LIBRARY DESTINATION bin/asi-plugins  COMPONENT Runtime)
  install (TARGETS ${PROJECT_NAME} CONFIGURATIONS RelWithDebInfo RUNTIME DESTINATION bini/asi-plugins LIBRARY DESTINATION bini/asi-plugins COMPONENT Runtime)
  install (TARGETS ${PROJECT_NAME} CONFIGURATIONS Debug          RUNTIME DESTINATION bind/asi-plugins LIBRARY DESTINATION bind/asi-plugins COMPONENT Runtime)
endmacro()

#-------------------------------------------------------------------------------
# Name:    INSTALL_PROJECT
# Purpose: Installs current project's output files.
#-------------------------------------------------------------------------------
macro (INSTALL_PROJECT)
   #------------------------------------------------------------------------------
   # Install as plugin for Analysis Situs
   #------------------------------------------------------------------------------
  if (NOT BUILD_ALGO_ONLY)
    INSTALL_PROJECT_AS_PLUGIN()
  endif()

  #------------------------------------------------------------------------------
  # Install as SDK
  #------------------------------------------------------------------------------

  install (TARGETS ${PROJECT_NAME}
           CONFIGURATIONS Release
           RUNTIME DESTINATION ${SDK_INSTALL_SUBDIR}bin COMPONENT Runtime
           ARCHIVE DESTINATION ${SDK_INSTALL_SUBDIR}lib COMPONENT Library
           LIBRARY DESTINATION ${SDK_INSTALL_SUBDIR}lib COMPONENT Library)

  install (TARGETS ${PROJECT_NAME}
           CONFIGURATIONS RelWithDebInfo
           RUNTIME DESTINATION ${SDK_INSTALL_SUBDIR}bini COMPONENT Runtime
           ARCHIVE DESTINATION ${SDK_INSTALL_SUBDIR}libi COMPONENT Library
           LIBRARY DESTINATION ${SDK_INSTALL_SUBDIR}libi COMPONENT Library)

  install (TARGETS ${PROJECT_NAME}
           CONFIGURATIONS Debug
           RUNTIME DESTINATION ${SDK_INSTALL_SUBDIR}bind COMPONENT Runtime
           ARCHIVE DESTINATION ${SDK_INSTALL_SUBDIR}libd COMPONENT Library
           LIBRARY DESTINATION ${SDK_INSTALL_SUBDIR}libd COMPONENT Library)

  if (MSVC)
    install (FILES $<TARGET_PDB_FILE:${PROJECT_NAME}> DESTINATION ${SDK_INSTALL_SUBDIR}bini CONFIGURATIONS RelWithDebInfo)
    install (FILES $<TARGET_PDB_FILE:${PROJECT_NAME}> DESTINATION ${SDK_INSTALL_SUBDIR}bind CONFIGURATIONS Debug)
  endif()

  install (FILES ${HEADERS_TO_INSTALL} DESTINATION ${SDK_INSTALL_SUBDIR}include)
endmacro()

#-------------------------------------------------------------------------------
# Name:    INSTALL_RUNTIME
# Purpose: Installs current project's runtime output files.
#-------------------------------------------------------------------------------
macro (INSTALL_RUNTIME)
  install (TARGETS ${PROJECT_NAME} CONFIGURATIONS Release RUNTIME DESTINATION bin  COMPONENT Runtime)
  install (TARGETS ${PROJECT_NAME} CONFIGURATIONS Debug   RUNTIME DESTINATION bind COMPONENT Runtime)

  set (SH_NAME "${PROJECT_NAME}.sh")
  string(REGEX REPLACE "Exe\\.sh$" "" SH_NAME_WO_EXE "${SH_NAME}")

  if (NOT WIN32 AND (EXISTS "${SH_NAME}" OR EXISTS "${SH_NAME_WO_EXE}"))
    if (EXISTS "${SH_NAME_WO_EXE}")
      set (SH_NAME "${SH_NAME_WO_EXE}")
    endif()

    install (FILES          ${SH_NAME}
             CONFIGURATIONS Release
             DESTINATION    bin
             PERMISSIONS    OWNER_EXECUTE OWNER_WRITE OWNER_READ
                            GROUP_EXECUTE GROUP_READ
                            WORLD_EXECUTE WORLD_READ)

    install (FILES          ${SH_NAME}
             CONFIGURATIONS Debug
             DESTINATION    bind
             PERMISSIONS    OWNER_EXECUTE OWNER_WRITE OWNER_READ
                            GROUP_EXECUTE GROUP_READ
                            WORLD_EXECUTE WORLD_READ)
  endif()
endmacro()

#-------------------------------------------------------------------------------
# Name:    INSTALL_TEST
# Purpose: Installs current test project's output files.
#-------------------------------------------------------------------------------
macro (INSTALL_TEST)
  if (WIN32)
    install(TARGETS ${PROJECT_NAME}
            RUNTIME DESTINATION "bin$<$<CONFIG:Debug>:d>$<$<CONFIG:RelWithDebInfo>:i>"
            LIBRARY DESTINATION "bin$<$<CONFIG:Debug>:d>$<$<CONFIG:RelWithDebInfo>:i>"
            COMPONENT Runtime)
  endif()
endmacro()

#-------------------------------------------------------------------------------
# Name:    CONFIGURE_EXE_PROTOTYPE
# Purpose: Configures exePROTOTYPE file for the current executable project.
#-------------------------------------------------------------------------------
macro (CONFIGURE_EXE_PROTOTYPE)
  set (X_COMPILER_BITNESS "x${COMPILER_BITNESS}")

  configure_file( ${CMAKE_SOURCE_DIR}/cmake/templates/exePROTOTYPE.vcxproj.user.in
                  ${${PROJECT_NAME}_BINARY_DIR}/${PROJECT_NAME}.vcxproj.user @ONLY)
endmacro()

#-------------------------------------------------------------------------------
# Name:    LINK_TO
# Purpose: Links to already defined projects.
#-------------------------------------------------------------------------------
macro (LINK_TO)
  foreach(arg ${ARGN})
    if (TARGET ${arg})
      get_target_property(_type ${arg} TYPE)
      if ( NOT _type STREQUAL "EXECUTABLE" )
        target_link_libraries( ${PROJECT_NAME} ${arg} )
      endif()
    endif()

    include_directories( SYSTEM ${${arg}_include_dir} )
  endforeach()
endmacro()

#-------------------------------------------------------------------------------
# Name:    INJECT_GIT_HASH
# Purpose: Configures project's header file.
#-------------------------------------------------------------------------------
macro (INJECT_GIT_HASH)
  message (STATUS "Git hash to inject into ${PROJECT_NAME}: ${GIT_HASH}")
  configure_file(${PROJECT_SOURCE_DIR}/${PROJECT_NAME}.h.in ${PROJECT_SOURCE_DIR}/${PROJECT_NAME}.h @ONLY)
endmacro()

#-------------------------------------------------------------------------------
# Name:    GENERATE_REFDOC
# Purpose: Creates project for reference documentation generation.
#-------------------------------------------------------------------------------
macro (GENERATE_REFDOC DOXYGEN_PROJECT_NAME INPUT_DIR INSTALL_DOC_DIR)
  ### Set Doxygen variables ###
  set (DOXYGEN_PROJECT_NAME "${DOXYGEN_PROJECT_NAME}")
  set (DOXYGEN_DIR          "${CMAKE_CURRENT_BINARY_DIR}/DOC")
  set (DOXYGEN_OUTPUT_DIR   "${DOXYGEN_DIR}/refdoc")
  set (DOXYGEN_INDEX_FILE   "${DOXYGEN_OUTPUT_DIR}/index.html")
  set (DOXYGEN_TAG          "${DOXYGEN_OUTPUT_DIR}/RefDoc.tag")
  set (DOXYGEN_INPUT_DIR    "${INPUT_DIR}")
  set (DOXYGEN_API_IMGS     "${CMAKE_CURRENT_SOURCE_DIR}/../imgs/algo")

  message (STATUS "DOXYGEN_API_IMGS: ${DOXYGEN_API_IMGS}")

  ### Generate Doxyfiles ###
  # Find all the public headers and make them as input for Doxygen.
  set (PUBLIC_HEADERS "")

  # Get actual list of targets.
  file (GLOB SRC_SUBDIRS RELATIVE "${DOXYGEN_INPUT_DIR}" "${DOXYGEN_INPUT_DIR}/*")

  # Add public headers to the Doxygen.
  foreach(T IN LISTS SRC_SUBDIRS)
    if (IS_DIRECTORY "${DOXYGEN_INPUT_DIR}/${T}")
      if (TARGET "${T}")
        file(GLOB_RECURSE SPH "${DOXYGEN_INPUT_DIR}/${T}/*.h*")
        list(APPEND PUBLIC_HEADERS "${SPH}")
      endif()
    endif()
  endforeach()

  set (DOXYGEN_INPUT_DIR "${PUBLIC_HEADERS}")

  # Replace ; with space so string adheres to Doxygen syntax
  string (REPLACE ";" " " DOXYGEN_INPUT_DIR "${DOXYGEN_INPUT_DIR}")

  # Replace variables inside @@ with the actual values
  set (DOXYFILE_IN  ${CMAKE_SOURCE_DIR}/docs/docapi/Doxyfile.in)
  set (DOXYFILE_OUT ${DOXYGEN_DIR}/Doxyfile)
  configure_file (${DOXYFILE_IN} ${DOXYFILE_OUT} @ONLY)

  set (DOXYGEN_INDEX_LOC "./refdoc/index.html") # keep it relative for proper work after install
  configure_file (${DOXYGEN_STATIC}/index_ref.html
                  ${DOXYGEN_DIR}/RefDoc.html @ONLY)

  ### Run  Doxygen ###
  add_custom_command (OUTPUT  ${DOXYGEN_INDEX_FILE}
                      COMMAND ${CMAKE_COMMAND} -E echo_append "Building API Documentation..."
                      COMMAND ${DOXYGEN_EXE} ${DOXYGEN_DIR}/Doxyfile
                      COMMAND ${CMAKE_COMMAND} -E echo "Done.")

  add_custom_target (${PROJECT_NAME} ALL DEPENDS ${DOXYGEN_INDEX_FILE})

  set_property (TARGET ${PROJECT_NAME} PROPERTY FOLDER Documentation)

  install (DIRECTORY ${DOXYGEN_OUTPUT_DIR}       DESTINATION "${INSTALL_DOC_DIR}")
  install (FILES     ${DOXYGEN_DIR}/RefDoc.html  DESTINATION "${INSTALL_DOC_DIR}")
endmacro()