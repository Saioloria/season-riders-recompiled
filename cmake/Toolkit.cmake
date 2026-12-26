file(GLOB toolkit_patches CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/patches/pcrecomp/*.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${toolkit_patches} "${PROJECT_SOURCE_DIR}/tools/toolkit.py")
execute_process(
  COMMAND ${Python3_EXECUTABLE} "${PROJECT_SOURCE_DIR}/tools/toolkit.py"
  OUTPUT_VARIABLE toolkit_folder OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY)
cmake_path(CONVERT "${toolkit_folder}" TO_CMAKE_PATH_LIST PCRECOMP_DIR)
list(LENGTH toolkit_patches toolkit_patch_count)
message(STATUS "pcrecomp: ${PCRECOMP_DIR}, ${toolkit_patch_count} patches")
