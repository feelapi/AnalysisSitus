# Tcl
ASITUS_THIRDPARTY_PRODUCT("tcl" "" "tcl.h" "tcl86")

macro (LINK_TCL)
  if (WIN32)
    set (TCL_LIB_FILES
      tcl86
    )
  else()
    set (TCL_LIB_FILES
      tcl8.6
    )
  endif()

  foreach (LIB_FILE ${TCL_LIB_FILES})
    if (WIN32)
      set (LIB_FILENAME "${LIB_FILE}${CMAKE_STATIC_LIBRARY_SUFFIX}")
    else()
      set (LIB_FILENAME "lib${LIB_FILE}${CMAKE_SHARED_LIBRARY_SUFFIX}")
    endif()

    target_link_libraries (${PROJECT_NAME} ${3RDPARTY_tcl_LIBRARY_DIR}/${LIB_FILENAME})
  endforeach()

  include_directories ( SYSTEM ${3RDPARTY_tcl_INCLUDE_DIR} )
endmacro()

# Freetype
ASITUS_THIRDPARTY_PRODUCT("freetype" "" "ft2build.h" "freetype")

# Freeimage
ASITUS_THIRDPARTY_PRODUCT("freeimage" "" "FreeImage.h" "FreeImage")

#--------------------------------------------------------------------------
# Installation
#--------------------------------------------------------------------------

if (NOT BUILD_ALGO_ONLY)
  if (WIN32)
    install (FILES ${3RDPARTY_tcl_DIR}/bin/tcl86.dll CONFIGURATIONS Release        DESTINATION bin)
    install (FILES ${3RDPARTY_tcl_DIR}/bin/tcl86.dll CONFIGURATIONS RelWithDebInfo DESTINATION bini)
    install (FILES ${3RDPARTY_tcl_DIR}/bin/tcl86.dll CONFIGURATIONS Debug          DESTINATION bind)

    install (FILES ${3RDPARTY_tcl_DIR}/lib/tcl8.6/thread2.6.7/thread267.dll CONFIGURATIONS Release        DESTINATION bin)
    install (FILES ${3RDPARTY_tcl_DIR}/lib/tcl8.6/thread2.6.7/thread267.dll CONFIGURATIONS RelWithDebInfo DESTINATION bini)
    install (FILES ${3RDPARTY_tcl_DIR}/lib/tcl8.6/thread2.6.7/thread267.dll CONFIGURATIONS Debug          DESTINATION bind)

    install (FILES ${3RDPARTY_tcl_DIR}/lib/tcl8.6/init.tcl CONFIGURATIONS Release        DESTINATION bin/lib/tcl8.6)
    install (FILES ${3RDPARTY_tcl_DIR}/lib/tcl8.6/init.tcl CONFIGURATIONS RelWithDebInfo DESTINATION bini/lib/tcl8.6)
    install (FILES ${3RDPARTY_tcl_DIR}/lib/tcl8.6/init.tcl CONFIGURATIONS Debug          DESTINATION bind/lib/tcl8.6)

    install (FILES ${3RDPARTY_tcl_DIR}/bin/zlib1.dll CONFIGURATIONS Release        DESTINATION bin)
    install (FILES ${3RDPARTY_tcl_DIR}/bin/zlib1.dll CONFIGURATIONS RelWithDebInfo DESTINATION bini)
    install (FILES ${3RDPARTY_tcl_DIR}/bin/zlib1.dll CONFIGURATIONS Debug          DESTINATION bind)

    # Freetype
    install (FILES ${3RDPARTY_freetype_DIR}/bin/freetype.dll CONFIGURATIONS Release        DESTINATION bin)
    install (FILES ${3RDPARTY_freetype_DIR}/bin/freetype.dll CONFIGURATIONS RelWithDebInfo DESTINATION bini)
    install (FILES ${3RDPARTY_freetype_DIR}/bin/freetype.dll CONFIGURATIONS Debug          DESTINATION bind)

    # Freeimage
    install (FILES ${3RDPARTY_freeimage_DIR}/bin/FreeImage.dll CONFIGURATIONS Release        DESTINATION bin)
    install (FILES ${3RDPARTY_freeimage_DIR}/bin/FreeImage.dll CONFIGURATIONS RelWithDebInfo DESTINATION bini)
    install (FILES ${3RDPARTY_freeimage_DIR}/bin/FreeImage.dll CONFIGURATIONS Debug          DESTINATION bind)
  else()
    install (FILES ${3RDPARTY_tcl_LIBRARY_DIR}/libtcl8.6.so CONFIGURATIONS Release        DESTINATION bin)
    install (FILES ${3RDPARTY_tcl_LIBRARY_DIR}/libtcl8.6.so CONFIGURATIONS RelWithDebInfo DESTINATION bini)
    install (FILES ${3RDPARTY_tcl_LIBRARY_DIR}/libtcl8.6.so CONFIGURATIONS Debug          DESTINATION bind)
  endif()
endif()
