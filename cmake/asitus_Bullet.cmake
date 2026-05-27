ASITUS_THIRDPARTY_PRODUCT("bullet" "" "bullet2.h" "Bullet3Common")

# DLL is useless
ASITUS_UNSET("3RDPARTY_bullet_DLL_DIR")

if (3RDPARTY_bullet_INCLUDE_DIR STREQUAL "")
  message (STATUS "... Bullet Include dir is not conventional")
  list (REMOVE_ITEM 3RDPARTY_NOT_INCLUDED 3RDPARTY_bullet_INCLUDE_DIR)
  set (3RDPARTY_bullet_INCLUDE_DIR ${3RDPARTY_bullet_DIR}/include CACHE FILEPATH "Non-conventional inc dir" FORCE)
endif()

message (STATUS "... Bullet Include dirs: ${3RDPARTY_bullet_INCLUDE_DIR}")
message (STATUS "... Bullet Library dirs: ${3RDPARTY_bullet_LIBRARY_DIR}")

string (REPLACE lib libd 3RDPARTY_bullet_LIBRARY_DIR_DEBUG ${3RDPARTY_bullet_LIBRARY_DIR})
if (3RDPARTY_bullet_LIBRARY_DIR_DEBUG AND EXISTS "${3RDPARTY_bullet_LIBRARY_DIR_DEBUG}")
  if (WIN32)
    if (NOT EXISTS "${3RDPARTY_bullet_LIBRARY_DIR_DEBUG}/Bullet3Common_Debug.lib")
      set (3RDPARTY_bullet_LIBRARY_DIR_DEBUG "" CACHE INTERNAL FORCE)
    endif()
  endif()
endif()

message (STATUS "... Bullet Debug Library dirs: ${3RDPARTY_bullet_LIBRARY_DIR_DEBUG}")
