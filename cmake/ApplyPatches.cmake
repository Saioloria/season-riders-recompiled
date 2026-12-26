file(GLOB patches "${PATCHES}/*.patch")
list(SORT patches)
get_filename_component(source "." ABSOLUTE)
get_filename_component(ceiling "${source}" DIRECTORY)
set(ENV{GIT_CEILING_DIRECTORIES} "${ceiling}")
foreach(patch IN LISTS patches)
  execute_process(
    COMMAND ${GIT} apply --reverse --check --ignore-whitespace "${patch}"
    RESULT_VARIABLE missing OUTPUT_QUIET ERROR_QUIET)
  if(missing)
    execute_process(COMMAND ${GIT} apply --ignore-whitespace "${patch}" COMMAND_ERROR_IS_FATAL ANY)
    message(STATUS "Applied ${patch}")
  endif()
endforeach()
