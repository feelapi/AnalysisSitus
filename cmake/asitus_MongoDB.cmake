# Specify the minimum version you require.
find_package (libmongoc-1.0 1.7 REQUIRED)

find_path (3RDPARTY_MONGOC_DLL_DIR NAMES libmongoc-1.0.dll
                                   PATHS ${libmongoc-1.0_DIR}/../../../
                                   PATH_SUFFIXES bin
                                   CMAKE_FIND_ROOT_PATH_BOTH
                                   NO_DEFAULT_PATH)

message ("--   mongoc found version \"${MONGOC_VERSION}\"")
message ("--   mongoc include path \"${MONGOC_INCLUDE_DIRS}\"")
message ("--   mongoc libraries \"${MONGOC_LIBRARIES}\"")
message ("--   mongoc binaries ${3RDPARTY_MONGOC_DLL_DIR}")

#get_cmake_property(_variableNames VARIABLES)
#list (SORT _variableNames)
#foreach (_variableName ${_variableNames})
#    message(STATUS "${_variableName}=${${_variableName}}")
#endforeach()
