#----------------------------------------------------------------
# Generated CMake target import file for configuration "Release".
#----------------------------------------------------------------

# Commands may need to know the format version.
set(CMAKE_IMPORT_FILE_VERSION 1)

# Import target "rah::net" for configuration "Release"
set_property(TARGET rah::net APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(rah::net PROPERTIES
  IMPORTED_LINK_INTERFACE_LANGUAGES_RELEASE "CXX"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/lib/librah_net.a"
  )

list(APPEND _cmake_import_check_targets rah::net )
list(APPEND _cmake_import_check_files_for_rah::net "${_IMPORT_PREFIX}/lib/librah_net.a" )

# Import target "rah::json" for configuration "Release"
set_property(TARGET rah::json APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(rah::json PROPERTIES
  IMPORTED_LINK_INTERFACE_LANGUAGES_RELEASE "CXX"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/lib/librah_json.a"
  )

list(APPEND _cmake_import_check_targets rah::json )
list(APPEND _cmake_import_check_files_for_rah::json "${_IMPORT_PREFIX}/lib/librah_json.a" )

# Commands beyond this point should not need to know the version.
set(CMAKE_IMPORT_FILE_VERSION)
