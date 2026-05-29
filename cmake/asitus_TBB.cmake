macro (LINK_TBB)
  if (WIN32)
    set (TBB_LIB_FILES
      tbb12
    )
  else()
    set (TBB_LIB_FILES
      tbb
    )
  endif()

  if (USE_THREADING)
    foreach (LIB_FILE ${TBB_LIB_FILES})
      if (WIN32)
        set (LIB_FILENAME "${LIB_FILE}${CMAKE_STATIC_LIBRARY_SUFFIX}")
        set (LIB_FILENAME_DEBUG "${LIB_FILE}_debug${CMAKE_STATIC_LIBRARY_SUFFIX}")
      else()
        set (LIB_FILENAME "lib${LIB_FILE}${CMAKE_SHARED_LIBRARY_SUFFIX}")
        set (LIB_FILENAME_DEBUG "${LIB_FILE}_debug${CMAKE_STATIC_LIBRARY_SUFFIX}")
      endif()

      if (3RDPARTY_TBB_LIBRARY_DIR_DEBUG AND EXISTS "${3RDPARTY_TBB_LIBRARY_DIR_DEBUG}/${LIB_FILENAME_DEBUG}")
        target_link_libraries (${PROJECT_NAME} debug     ${3RDPARTY_TBB_LIBRARY_DIR_DEBUG}/${LIB_FILENAME_DEBUG})
        target_link_libraries (${PROJECT_NAME} optimized ${3RDPARTY_TBB_LIBRARY_DIR}/${LIB_FILENAME})
      elseif (EXISTS "${3RDPARTY_TBB_LIBRARY_DIR}/${LIB_FILENAME_DEBUG}")
        target_link_libraries (${PROJECT_NAME} debug     ${3RDPARTY_TBB_LIBRARY_DIR}/${LIB_FILENAME_DEBUG})
        target_link_libraries (${PROJECT_NAME} optimized ${3RDPARTY_TBB_LIBRARY_DIR}/${LIB_FILENAME})
      else()
        target_link_libraries (${PROJECT_NAME} ${3RDPARTY_TBB_LIBRARY_DIR}/${LIB_FILENAME})
      endif()
    endforeach()

    include_directories( SYSTEM "${3RDPARTY_TBB_INCLUDE_DIR}" )
    include_directories( SYSTEM "${3RDPARTY_TBB_INCLUDE_DIR}/tbb" )
  endif()
endmacro()

if (NOT USE_THREADING)
  message (STATUS "Usetting TBB 3-rd party")
  ASITUS_UNSET_3RDPARTY("TBB")
  return()
endif()

add_definitions (-DHAVE_TBB)
add_definitions (-DUSE_THREADING)

if (WIN32)
  ASITUS_THIRDPARTY_PRODUCT("TBB" "oneapi" "" "tbb12")
else()
  ASITUS_THIRDPARTY_PRODUCT("TBB" "oneapi" "" "tbb")
endif()

message (STATUS "... TBB Include dirs: ${3RDPARTY_TBB_INCLUDE_DIR}")
message (STATUS "... TBB Library dirs: ${3RDPARTY_TBB_LIBRARY_DIR}")
message (STATUS "... TBB Binary  dirs: ${3RDPARTY_TBB_DLL_DIR}")

string (REPLACE lib libd 3RDPARTY_TBB_LIBRARY_DIR_DEBUG ${3RDPARTY_TBB_LIBRARY_DIR})
if (3RDPARTY_TBB_LIBRARY_DIR_DEBUG AND EXISTS "${3RDPARTY_TBB_LIBRARY_DIR_DEBUG}")
  if (WIN32)
    if (NOT EXISTS "${3RDPARTY_TBB_LIBRARY_DIR_DEBUG}/tbb12_debug.lib")
      set (3RDPARTY_TBB_LIBRARY_DIR_DEBUG "" CACHE INTERNAL FORCE)
    endif()
  else()
    if (NOT EXISTS "${3RDPARTY_TBB_LIBRARY_DIR_DEBUG}/libtbb12_debug.so")
      set (3RDPARTY_TBB_LIBRARY_DIR_DEBUG "" CACHE INTERNAL FORCE)
    endif()
  endif()
endif()

if (WIN32)
  string (REPLACE bin bind 3RDPARTY_TBB_DLL_DIR_DEBUG ${3RDPARTY_TBB_DLL_DIR})
  if (3RDPARTY_TBB_DLL_DIR_DEBUG AND EXISTS "${3RDPARTY_TBB_DLL_DIR_DEBUG}")
    if (NOT EXISTS "${3RDPARTY_TBB_DLL_DIR_DEBUG}/tbb12_debug.dll")
      set (3RDPARTY_TBB_DLL_DIR_DEBUG "" CACHE INTERNAL FORCE)
    endif()
  endif()
endif()

message (STATUS "... TBB Debug Library dirs: ${3RDPARTY_TBB_LIBRARY_DIR_DEBUG}")
message (STATUS "... TBB Debug Binary  dirs: ${3RDPARTY_TBB_DLL_DIR_DEBUG}")


#--------------------------------------------------------------------------
# Installation
#--------------------------------------------------------------------------

if (NOT BUILD_ALGO_ONLY)
  if (WIN32)
    if (USE_THREADING)
      install (FILES ${3RDPARTY_TBB_DLL_DIR}/tbb12.dll             CONFIGURATIONS Release        DESTINATION bin)
      install (FILES ${3RDPARTY_TBB_DLL_DIR}/tbb12.dll             CONFIGURATIONS RelWithDebInfo DESTINATION bini)
      install (FILES ${3RDPARTY_TBB_DLL_DIR_DEBUG}/tbb12_debug.dll CONFIGURATIONS Debug          DESTINATION bind)
    endif()
  endif()
endif()
