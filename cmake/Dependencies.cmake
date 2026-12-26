# From The Found Expedition by fthomys, https://github.com/fthomys/the-found-expedition
# License: GPL-3.0-or-later. Changed for this project on 2026-12-26.
set(FETCHCONTENT_BASE_DIR "${PROJECT_SOURCE_DIR}/build/deps" CACHE PATH "Downloaded libraries")
include(FetchContent)

set(SDL_STATIC ON CACHE INTERNAL "")
set(SDL_SHARED OFF CACHE INTERNAL "")
set(SDL_TEST_LIBRARY OFF CACHE INTERNAL "")
set(SDL_INSTALL OFF CACHE INTERNAL "")
set(SDL_CAMERA OFF CACHE INTERNAL "")

function(sr_patch_command result name)
  set(folder "${PROJECT_SOURCE_DIR}/patches/${name}")
  file(GLOB patches CONFIGURE_DEPENDS "${folder}/*.patch")
  if(patches)
    find_package(Git REQUIRED)
    set(key "")
    foreach(patch IN LISTS patches)
      file(SHA256 "${patch}" hash)
      string(APPEND key "${hash}")
    endforeach()
    string(SHA256 key "${key}")
    set(${result} PATCH_COMMAND ${CMAKE_COMMAND} "-DGIT=${GIT_EXECUTABLE}" "-DPATCHES=${folder}" "-DKEY=${key}"
      -P "${PROJECT_SOURCE_DIR}/cmake/ApplyPatches.cmake" PARENT_SCOPE)
  else()
    set(${result} "" PARENT_SCOPE)
  endif()
endfunction()

sr_patch_command(sdl_patch sdl)
FetchContent_Declare(SDL3
  URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
  URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
  ${sdl_patch}
  EXCLUDE_FROM_ALL SYSTEM)
if(NOT EXISTS "${FETCHCONTENT_BASE_DIR}/sdl3-src/CMakeLists.txt")
  message(STATUS "Downloading SDL3")
endif()
FetchContent_MakeAvailable(SDL3)
