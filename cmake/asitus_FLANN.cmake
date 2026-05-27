ASITUS_THIRDPARTY_PRODUCT("flann" "" "flann.h" "flann")

if (3RDPARTY_flann_INCLUDE_DIR STREQUAL "")
  message (STATUS "... FLANN Include dir is not conventional")
  list (REMOVE_ITEM 3RDPARTY_NOT_INCLUDED 3RDPARTY_flann_INCLUDE_DIR)
  set (3RDPARTY_flann_INCLUDE_DIR ${3RDPARTY_flann_DIR}/include CACHE FILEPATH "Non-conventional inc dir" FORCE)
endif()

message (STATUS "... FLANN Include dirs: ${3RDPARTY_flann_INCLUDE_DIR}")
message (STATUS "... FLANN Library dirs: ${3RDPARTY_flann_LIBRARY_DIR}")
message (STATUS "... FLANN Binary  dirs: ${3RDPARTY_flann_DLL_DIR}")

string (REPLACE lib libd 3RDPARTY_flann_LIBRARY_DIR_DEBUG ${3RDPARTY_flann_LIBRARY_DIR})
if (3RDPARTY_flann_LIBRARY_DIR_DEBUG AND EXISTS "${3RDPARTY_flann_LIBRARY_DIR_DEBUG}")
  if (WIN32)
    if (NOT EXISTS "${3RDPARTY_flann_LIBRARY_DIR_DEBUG}/flann.lib")
      set (3RDPARTY_flann_LIBRARY_DIR_DEBUG "" CACHE INTERNAL FORCE)
    endif()
  else()
    if (NOT EXISTS "${3RDPARTY_flann_LIBRARY_DIR_DEBUG}/libflann.so")
      set (3RDPARTY_flann_LIBRARY_DIR_DEBUG "" CACHE INTERNAL FORCE)
    endif()
  endif()
endif()

if (WIN32)
  string (REPLACE bin bind 3RDPARTY_flann_DLL_DIR_DEBUG ${3RDPARTY_flann_DLL_DIR})
  if (3RDPARTY_flann_DLL_DIR_DEBUG AND EXISTS "${3RDPARTY_flann_DLL_DIR_DEBUG}")
    if (NOT EXISTS "${3RDPARTY_flann_DLL_DIR_DEBUG}/flann.dll")
      set (3RDPARTY_flann_DLL_DIR_DEBUG "" CACHE INTERNAL FORCE)
    endif()
  endif()
endif()

message (STATUS "... FLANN Debug Library dirs: ${3RDPARTY_flann_LIBRARY_DIR_DEBUG}")
message (STATUS "... FLANN Debug Binary  dirs: ${3RDPARTY_flann_DLL_DIR_DEBUG}")

#--------------------------------------------------------------------------
# Installation
if (WIN32)
  install (FILES ${3RDPARTY_flann_DLL_DIR}/flann.dll DESTINATION bin)
  install (FILES ${3RDPARTY_flann_DLL_DIR}/flann_cpp.dll DESTINATION bin)
endif()
