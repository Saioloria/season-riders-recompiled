cmake_minimum_required(VERSION 3.28)
project(SeasonRidersRecompiled VERSION 0.1.0 LANGUAGES C)

if(MSVC AND NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "Visual Studio only builds the 32-bit program for comparing. The preset is x86, the one for playing is x64")
endif()

set(SR_VERSION "${PROJECT_VERSION}" CACHE STRING "Version as the programs show it")
if(NOT DEFINED SR_COMMITTED)
  execute_process(COMMAND git log -1 --format=%ct WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" OUTPUT_VARIABLE SR_COMMITTED OUTPUT_STRIP_TRAILING_WHITESPACE)
endif()
if(NOT SR_COMMITTED MATCHES "^[0-9]+$")
  set(SR_COMMITTED 0)
endif()

set(SR_DISCORD_APPLICATION "1586786951799902260" CACHE STRING "Number of our application at Discord, empty for none")

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT MSVC)
  if(WIN32)
    enable_language(RC)
  endif()
  include(cmake/Game.cmake)
  return()
endif()

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(EXISTS "${PROJECT_SOURCE_DIR}/.venv/Scripts/python.exe")
  set(Python3_EXECUTABLE "${PROJECT_SOURCE_DIR}/.venv/Scripts/python.exe")
endif()
find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
include(cmake/Toolkit.cmake)
include(cmake/Dependencies.cmake)

add_link_options(/INCREMENTAL:NO)

set(SR_GEN_DIR "${PROJECT_SOURCE_DIR}/gen" CACHE PATH "Folder with the translated engine builds")

add_library(native32 STATIC
  ${PCRECOMP_DIR}/runtime/native32/native32.c
  ${PCRECOMP_DIR}/runtime/recomp32/crash_report.c
  ${PCRECOMP_DIR}/runtime/recomp32/image_loader.c
  ${PCRECOMP_DIR}/runtime/recomp32/recomp_trace.c)
target_include_directories(native32 PUBLIC ${PCRECOMP_DIR}/runtime/native32 ${PCRECOMP_DIR}/runtime/recomp32)
target_compile_options(native32 PRIVATE /w)
target_compile_definitions(native32 PUBLIC RECOMP_FLAT_MEMORY RECOMP_LOCAL_REGS RECOMP_X87_RING RECOMP_X87_LOCAL RECOMP_RESOLVE_CACHE=16384)

file(GLOB prompt_pictures CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/assets/prompts/*.png" "${PROJECT_SOURCE_DIR}/assets/wheel/*.png" "${PROJECT_SOURCE_DIR}/assets/bar/*.png")
add_custom_command(OUTPUT "${PROJECT_BINARY_DIR}/prompt_files.c"
  COMMAND ${CMAKE_COMMAND} "-DFOLDER=${PROJECT_SOURCE_DIR}/assets" "-DOUTPUT=${PROJECT_BINARY_DIR}/prompt_files.c"
    -P "${PROJECT_SOURCE_DIR}/cmake/Embed.cmake"
  DEPENDS ${prompt_pictures} cmake/Embed.cmake)

add_library(runtime STATIC
  runtime/api.c runtime/computer.c runtime/controls.c runtime/crash.c runtime/curve.c runtime/device.c runtime/direct3d.c runtime/discord.c runtime/display.c runtime/effects.c runtime/effects_corners.c runtime/effects_grass.c runtime/effects_air.c runtime/effects_finish.c runtime/effects_ground.c runtime/effects_puffs.c runtime/effects_halo.c runtime/effects_snow.c runtime/effects_sun.c runtime/effects_things.c runtime/effects_tracks.c runtime/engine.c runtime/focus.c runtime/font_pictures.c runtime/game_fixes.c runtime/gamepad.c runtime/touch.c runtime/hash.c runtime/hidden.c runtime/hook_controls.c runtime/hook_math.c runtime/hook_physics.c runtime/original.c runtime/steady_heap.c runtime/hook_animate.c runtime/hook_quest.c runtime/hook_script.c runtime/hook_text.c runtime/hook_view.c runtime/imports.c runtime/input.c runtime/input_direct.c runtime/knock.c runtime/rider.c runtime/guest_flat.c runtime/interact.c runtime/letters.c runtime/loading.c runtime/log.c
  runtime/main.c runtime/machine_flat.c runtime/menu_extras.c runtime/options.c runtime/pages.c runtime/pointer.c runtime/view.c
  runtime/profile.c runtime/prompts.c runtime/prompt_pictures.c runtime/quality.c runtime/quest_log.c runtime/render9.c runtime/repeat.c runtime/render9_resource.c runtime/render9_draw.c runtime/render9_ways.c runtime/reshade.c runtime/watch.c runtime/window.c runtime/saving.c runtime/settings.c runtime/settings_menu.c runtime/draft.c runtime/words.c "${PROJECT_BINARY_DIR}/prompt_files.c" runtime/shadow.c runtime/measure.c runtime/mixer.c runtime/mod_files.c runtime/mods.c runtime/mouse.c runtime/dock.c runtime/hud.c runtime/notice.c runtime/pace.c runtime/packs.c runtime/pack_names.c runtime/texture_file.c runtime/images.c runtime/sound.c runtime/sound_device.c runtime/start.c runtime/test_run.c runtime/texts.c runtime/trace9.c runtime/trial.c runtime/vtable.c runtime/caption.c runtime/clip.c runtime/photo.c runtime/wheel.c runtime/hints.c runtime/bar.c runtime/paint.c runtime/figure.c runtime/draw_list.c runtime/film.c runtime/texture_key.c runtime/graphics.c runtime/shortcuts.c)
target_include_directories(runtime PUBLIC runtime)
target_include_directories(runtime SYSTEM PRIVATE ${STB_DIR})
target_compile_definitions(runtime PRIVATE SR_VERSION="${SR_VERSION}" SR_DISCORD_APPLICATION="${SR_DISCORD_APPLICATION}" WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
target_compile_options(runtime PRIVATE /W4 /WX /utf-8 /external:W0 /external:I ${PCRECOMP_DIR}/runtime)
target_link_libraries(runtime PUBLIC native32 SDL3::SDL3 bcrypt d3d9 dbghelp dxgi dinput8 dsound shell32 user32 winmm)

enable_testing()
include(${PCRECOMP_DIR}/cmake/pcrecomp_gen.cmake)
foreach(engine IN ITEMS 2007-12 2008-06 2008-11)
  foreach(suffix IN ITEMS "" "-patched")
    set(name ${engine}${suffix})
    if(NOT EXISTS "${SR_GEN_DIR}/${name}/src/engine_info.c")
      continue()
    endif()
    add_executable(season-riders-${name} runtime/code_static.c)
    pcrecomp_gen_sources(season-riders-${name} DIR "${SR_GEN_DIR}/${name}/src"
      OPTIONS "$<$<CONFIG:Release>:/O2>")
    target_link_libraries(season-riders-${name} PRIVATE runtime)
    target_compile_options(season-riders-${name} PRIVATE /MP /bigobj)
    target_compile_definitions(season-riders-${name} PRIVATE RECOMP_X87_PC)
    target_link_options(season-riders-${name} PRIVATE
      /BASE:0x20000000 /DYNAMICBASE:NO /NXCOMPAT /STACK:262144 /SAFESEH:NO /MAP)
    add_test(NAME start-${name} COMMAND season-riders-${name} --version)
    set_tests_properties(start-${name} PROPERTIES PASS_REGULAR_EXPRESSION "Season Riders Recompiled ${SR_VERSION}")
  endforeach()
endforeach()
