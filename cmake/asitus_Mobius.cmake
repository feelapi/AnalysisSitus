macro (LINK_MOBIUS)
  if (USE_MOBIUS)
    foreach (LIB_FILE IN LISTS ARGV)
      if (WIN32)
        set (LIB_FILENAME "${LIB_FILE}${CMAKE_STATIC_LIBRARY_SUFFIX}")
      else()
        set (LIB_FILENAME "lib${LIB_FILE}${CMAKE_SHARED_LIBRARY_SUFFIX}")
      endif()

      if (3RDPARTY_mobius_LIBRARY_DIR_DEBUG AND EXISTS "${3RDPARTY_mobius_LIBRARY_DIR_DEBUG}/${LIB_FILENAME}")
        target_link_libraries (${PROJECT_NAME} debug     ${3RDPARTY_mobius_LIBRARY_DIR_DEBUG}/${LIB_FILENAME})
        target_link_libraries (${PROJECT_NAME} optimized ${3RDPARTY_mobius_LIBRARY_DIR}/${LIB_FILENAME})
      else()
        target_link_libraries (${PROJECT_NAME} ${3RDPARTY_mobius_LIBRARY_DIR}/${LIB_FILENAME})
      endif()
    endforeach()

    include_directories( SYSTEM ${3RDPARTY_mobius_INCLUDE_DIR} )
  endif()
endmacro()

if (NOT USE_MOBIUS)
  ASITUS_UNSET_3RDPARTY("mobius")
  return()
endif()

add_definitions (-DUSE_MOBIUS)

ASITUS_THIRDPARTY_PRODUCT("mobius" "" "core.h" "mobiusCore")

if (3RDPARTY_mobius_INCLUDE_DIR STREQUAL "")
  list (REMOVE_ITEM 3RDPARTY_NOT_INCLUDED 3RDPARTY_mobius_INCLUDE_DIR)
  set (3RDPARTY_mobius_INCLUDE_DIR ${3RDPARTY_mobius_DIR}/include CACHE FILEPATH "Non-conventional inc dir" FORCE)
endif()

message (STATUS "... Mobius Include dirs: ${3RDPARTY_mobius_INCLUDE_DIR}")
message (STATUS "... Mobius Library dirs: ${3RDPARTY_mobius_LIBRARY_DIR}")
message (STATUS "... Mobius Binary  dirs: ${3RDPARTY_mobius_DLL_DIR}")

string (REPLACE lib libd 3RDPARTY_mobius_LIBRARY_DIR_DEBUG ${3RDPARTY_mobius_LIBRARY_DIR})
if (3RDPARTY_mobius_LIBRARY_DIR_DEBUG AND EXISTS "${3RDPARTY_mobius_LIBRARY_DIR_DEBUG}")
  if (WIN32)
    if (NOT EXISTS "${3RDPARTY_mobius_LIBRARY_DIR_DEBUG}/mobiusCore.lib")
      set (3RDPARTY_mobius_LIBRARY_DIR_DEBUG "" CACHE INTERNAL "" FORCE)
    endif()
  else()
    if (NOT EXISTS "${3RDPARTY_mobius_LIBRARY_DIR_DEBUG}/libmobiusCore.so")
      set (3RDPARTY_mobius_LIBRARY_DIR_DEBUG "" CACHE INTERNAL "" FORCE)
    endif()
  endif()
endif()

if (WIN32)
  string (REPLACE bin bind 3RDPARTY_mobius_DLL_DIR_DEBUG ${3RDPARTY_mobius_DLL_DIR})
  if (3RDPARTY_mobius_DLL_DIR_DEBUG AND EXISTS "${3RDPARTY_mobius_DLL_DIR_DEBUG}")
    if (NOT EXISTS "${3RDPARTY_mobius_DLL_DIR_DEBUG}/mobiusCore.dll")
      set (3RDPARTY_mobius_DLL_DIR_DEBUG "" CACHE INTERNAL "" FORCE)
    endif()
  endif()
endif()

message (STATUS "... Mobius Debug Library dirs: ${3RDPARTY_mobius_LIBRARY_DIR_DEBUG}")
message (STATUS "... Mobius Debug Binary  dirs: ${3RDPARTY_mobius_DLL_DIR_DEBUG}")

#--------------------------------------------------------------------------
# Installation
#--------------------------------------------------------------------------

if (NOT BUILD_ALGO_ONLY)
  set (LIBS
    mobiusCore
    mobiusBSpl
    mobiusPoly
    mobiusGeom
    mobiusCascade
    mobiusNest
  )

  ASITUS_INSTALL_3RDPARTY (LIBS "mobius")
endif()
