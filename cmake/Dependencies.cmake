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

set(STB_COMMIT 21866938dc8288aec83f31bb02e655a0d3847cd7)
set(STB_DIR "${FETCHCONTENT_BASE_DIR}/stb")
foreach(entry IN ITEMS
    stb_dxt.h=8f1a6cc3af7057679a36d32915aff15894521170bcdf95f47c101fdbb1f90500
    stb_image.h=dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020
    stb_truetype.h=428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f)
  string(REPLACE "=" ";" entry "${entry}")
  list(GET entry 0 file)
  list(GET entry 1 hash)
  file(DOWNLOAD "https://raw.githubusercontent.com/nothings/stb/${STB_COMMIT}/${file}" "${STB_DIR}/${file}"
    EXPECTED_HASH SHA256=${hash})
endforeach()

set(DXVK_FOLDER "${FETCHCONTENT_BASE_DIR}/dxvk")
set(DXVK_LIBRARY "${DXVK_FOLDER}/dxvk-3.2.1/x32/d3d9.dll")
if(NOT EXISTS "${DXVK_LIBRARY}")
  message(STATUS "Downloading DXVK")
  file(DOWNLOAD https://github.com/doitsujin/dxvk/releases/download/v3.2.1/dxvk-3.2.1.tar.gz "${DXVK_FOLDER}/dxvk-3.2.1.tar.gz"
    EXPECTED_HASH SHA256=18798917339c189a6b310f7f72a52fb85bbffc3b2c947b7934b5d271e522405c)
  file(ARCHIVE_EXTRACT INPUT "${DXVK_FOLDER}/dxvk-3.2.1.tar.gz" DESTINATION "${DXVK_FOLDER}" PATTERNS "*/x32/d3d9.dll")
endif()
file(SHA256 "${DXVK_LIBRARY}" dxvk_hash)
if(NOT dxvk_hash STREQUAL "a55b3977be2d0772acdecab9c8dd77737ca796482cc9153ebd98e4a915bcfa99")
  message(FATAL_ERROR "${DXVK_LIBRARY} is not the library of DXVK 3.2.1, delete ${DXVK_FOLDER} and configure again")
endif()

set(CAPSTONE_ARCHITECTURE_DEFAULT OFF CACHE INTERNAL "")
set(CAPSTONE_X86_SUPPORT ON CACHE INTERNAL "")
set(CAPSTONE_X86_ATT_DISABLE ON CACHE INTERNAL "")
set(CAPSTONE_BUILD_DIET OFF CACHE INTERNAL "")
set(CAPSTONE_BUILD_MACOS_THIN ON CACHE INTERNAL "")
FetchContent_Declare(capstone
  URL https://github.com/capstone-engine/capstone/releases/download/5.0.9/capstone-5.0.9.tar.xz
  URL_HASH SHA256=1b70351879f6998998ebcbe09bd5f3c5e27127e985af14722cbe52c11c35178e
  EXCLUDE_FROM_ALL SYSTEM)
if(NOT EXISTS "${FETCHCONTENT_BASE_DIR}/capstone-src/CMakeLists.txt")
  message(STATUS "Downloading Capstone")
endif()
FetchContent_MakeAvailable(capstone)
