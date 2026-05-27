macro (LINK_LICENSECC)
  if (USE_LICENSECC)
    set (LICENSECC_LIB_FILES
      licensecc_static
    )

    # System libraries coming along with the licensecc
    if (WIN32)
      set (SYS_LIB_FILES bcrypt)
    else()
      set (SYS_LIB_FILES crypto)
    endif()

    foreach (LIB_FILE ${LICENSECC_LIB_FILES})
      if (WIN32)
        set (LIB_FILENAME "${LIB_FILE}${CMAKE_STATIC_LIBRARY_SUFFIX}")
        target_link_libraries (${PROJECT_NAME} debug ${3RDPARTY_licensecc_LIBRARY_DIR}/ASI_EXTENSIONS/libd/${LIB_FILENAME})
        target_link_libraries (${PROJECT_NAME} optimized ${3RDPARTY_licensecc_LIBRARY_DIR}/ASI_EXTENSIONS/lib/${LIB_FILENAME})
      else()
        set (LIB_FILENAME "lib${LIB_FILE}${CMAKE_STATIC_LIBRARY_SUFFIX}")
        target_link_libraries (${PROJECT_NAME} ${3RDPARTY_licensecc_LIBRARY_DIR}/ASI_EXTENSIONS/${LIB_FILENAME})                  
      endif()
    endforeach()

    foreach (LIB_FILE ${SYS_LIB_FILES})
      set (LIB_FILENAME "${LIB_FILE}${CMAKE_STATIC_LIBRARY_SUFFIX}")
      target_link_libraries (${PROJECT_NAME} ${LIB_FILENAME})
    endforeach()

    include_directories( SYSTEM
                         ${3RDPARTY_licensecc_INCLUDE_DIR}
                         ${3RDPARTY_licensecc_INCLUDE_DIR}/ASI_EXTENSIONS)
  endif()
endmacro()

if (NOT USE_LICENSECC)
  ASITUS_UNSET_3RDPARTY("licensecc")
  return()
endif()

message (STATUS "Processing Licensecc 3-rd party")

add_definitions (-DUSE_LICENSECC)

if (NOT DEFINED 3RDPARTY_licensecc_DIR)
  set (3RDPARTY_licensecc_DIR ""
       CACHE PATH
       "The directory containing Licensecc")
endif()

if (3RDPARTY_licensecc_DIR STREQUAL "")
  list (APPEND 3RDPARTY_NOT_INCLUDED 3RDPARTY_licensecc_DIR)
endif()

set (3RDPARTY_licensecc_INCLUDE_DIR "${3RDPARTY_licensecc_DIR}/include/licensecc" CACHE PATH "The directory containing Licensecc.")
set (3RDPARTY_licensecc_LIBRARY_DIR "${3RDPARTY_licensecc_DIR}/licensecc" CACHE FILEPATH "")

message (STATUS "... licensecc Include dirs: ${3RDPARTY_licensecc_INCLUDE_DIR}")
message (STATUS "... licensecc Library dirs: ${3RDPARTY_licensecc_LIBRARY_DIR}")
