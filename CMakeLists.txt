cmake_minimum_required(VERSION 3.28)
project(SeasonRidersRecompiled VERSION 0.1.0 LANGUAGES C)

if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "The game is a 32-bit program. Configure with: cmake --preset x86")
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
if(NOT WIN32)
  include(cmake/Elsewhere.cmake)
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
  runtime/api.c runtime/controls.c runtime/crash.c runtime/device.c runtime/direct3d.c runtime/discord.c runtime/display.c runtime/engine.c runtime/focus.c runtime/font_pictures.c runtime/game_fixes.c runtime/gamepad.c runtime/hash.c runtime/hook_controls.c runtime/hook_math.c runtime/hook_physics.c runtime/original.c runtime/steady_heap.c runtime/hook_animate.c runtime/hook_quest.c runtime/hook_script.c runtime/hook_text.c runtime/imports.c runtime/input.c runtime/interact.c runtime/letters.c runtime/log.c
  runtime/main.c runtime/menu_extras.c runtime/options.c runtime/pages.c runtime/pointer.c runtime/view.c
  runtime/profile.c runtime/prompts.c runtime/prompt_pictures.c runtime/quality.c runtime/quest_log.c runtime/render9.c runtime/render9_resource.c runtime/render9_draw.c runtime/reshade.c runtime/window.c runtime/saving.c runtime/settings.c runtime/settings_menu.c runtime/words.c "${PROJECT_BINARY_DIR}/prompt_files.c" runtime/shadow.c runtime/mixer.c runtime/mouse.c runtime/hud.c runtime/notice.c runtime/pace.c runtime/packs.c runtime/pack_names.c runtime/texture_file.c runtime/images.c runtime/sound.c runtime/sound_device.c runtime/start.c runtime/test_run.c runtime/texts.c runtime/trace9.c runtime/vtable.c runtime/caption.c runtime/wheel.c runtime/bar.c runtime/paint.c runtime/snow.c runtime/texture_key.c runtime/graphics.c runtime/shortcuts.c)
target_include_directories(runtime PUBLIC runtime)
target_include_directories(runtime SYSTEM PRIVATE ${STB_DIR})
target_compile_definitions(runtime PRIVATE SR_VERSION="${SR_VERSION}" SR_DISCORD_APPLICATION="${SR_DISCORD_APPLICATION}" WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
target_compile_options(runtime PRIVATE /W4 /WX /utf-8 /external:W0 /external:I ${PCRECOMP_DIR}/runtime)
target_link_libraries(runtime PUBLIC native32 SDL3::SDL3 bcrypt d3d9 dbghelp dxgi dinput8 dsound shell32 user32 winmm)

enable_testing()
add_subdirectory(recomp)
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

add_executable(season-riders-game runtime/code_host.c)
target_link_libraries(season-riders-game PRIVATE runtime)
target_compile_definitions(season-riders-game PRIVATE RECOMP_X87_PC _CRT_SECURE_NO_WARNINGS)
target_compile_options(season-riders-game PRIVATE /W4 /WX /external:W0 /external:I ${PCRECOMP_DIR}/runtime)
target_link_options(season-riders-game PRIVATE /BASE:0x20000000 /DYNAMICBASE:NO /NXCOMPAT /STACK:262144 /SAFESEH:NO /MAP)

file(GLOB shaders CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/launcher/shaders/*")
add_custom_command(OUTPUT "${PROJECT_BINARY_DIR}/shader_files.c"
  COMMAND ${CMAKE_COMMAND} "-DFOLDER=${PROJECT_SOURCE_DIR}/launcher/shaders" "-DOUTPUT=${PROJECT_BINARY_DIR}/shader_files.c"
    -P "${PROJECT_SOURCE_DIR}/cmake/EmbedText.cmake"
  DEPENDS ${shaders} cmake/EmbedText.cmake)

add_library(launcher STATIC
  launcher/archive.c launcher/artwork.c launcher/book.c launcher/column.c launcher/downloads.c launcher/draw.c launcher/engine_none.c launcher/enlarge.c launcher/events.c launcher/games.c launcher/gl.c
  launcher/grid.c launcher/medals.c launcher/menu.c launcher/pack_files.c launcher/pack_maker.c launcher/package.c launcher/parts.c launcher/phrases.c launcher/pictures.c launcher/platform_windows.c launcher/preferences.c
  launcher/reshade_setup.c launcher/ribbon.c launcher/scene.c launcher/script.c launcher/sharpen.c launcher/textures.c launcher/ui.c launcher/updates.c launcher/window.c launcher/work.c
  "${PROJECT_BINARY_DIR}/shader_files.c")
target_include_directories(launcher PUBLIC launcher)
target_compile_definitions(launcher PRIVATE SR_VERSION="${SR_VERSION}" SR_COMMITTED=${SR_COMMITTED}LL WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
target_compile_options(launcher PRIVATE /W4 /WX /utf-8 /external:W0 /external:I ${PCRECOMP_DIR}/runtime)
target_include_directories(launcher SYSTEM PRIVATE ${STB_DIR})
target_link_libraries(launcher PUBLIC runtime opengl32 winhttp)

add_executable(season-riders-launcher launcher/main.c launcher/season-riders.rc)
target_link_libraries(season-riders-launcher PRIVATE launcher)
target_compile_definitions(season-riders-launcher PRIVATE SR_VERSION="${SR_VERSION}" WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
target_compile_options(season-riders-launcher PRIVATE $<$<COMPILE_LANGUAGE:C>:/W4 /WX /utf-8 /external:W0 /external:I ${PCRECOMP_DIR}/runtime>)
target_link_options(season-riders-launcher PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
add_custom_target(launcher-files COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${PROJECT_SOURCE_DIR}/assets/launcher"
  "$<TARGET_FILE_DIR:season-riders-launcher>/launcher")
add_dependencies(season-riders-launcher launcher-files)

add_library(setup STATIC setup/install.c setup/front.c setup/system_windows.c setup/words.c)
target_include_directories(setup PUBLIC setup)
target_compile_definitions(setup PRIVATE SR_VERSION="${SR_VERSION}" WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
target_compile_options(setup PRIVATE /W4 /WX /utf-8 /external:W0 /external:I ${PCRECOMP_DIR}/runtime)
target_link_libraries(setup PUBLIC launcher ole32 uuid)

add_executable(season-riders-setup setup/main.c launcher/season-riders.rc)
target_link_libraries(season-riders-setup PRIVATE setup)
target_compile_definitions(season-riders-setup PRIVATE WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
target_compile_options(season-riders-setup PRIVATE $<$<COMPILE_LANGUAGE:C>:/W4 /WX /utf-8 /external:W0 /external:I ${PCRECOMP_DIR}/runtime>)
target_link_options(season-riders-setup PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
add_dependencies(season-riders-setup launcher-files)

add_executable(test-prompts tests/test_prompts.c)
target_link_libraries(test-prompts PRIVATE runtime)
foreach(path IN ITEMS player original test-run)
  add_test(NAME prompts-${path} COMMAND test-prompts "${PROJECT_BINARY_DIR}/prompts-${path}.bmp" ${path})
  set_tests_properties(prompts-${path} PROPERTIES SKIP_RETURN_CODE 77)
endforeach()

add_test(NAME prompts-first-start COMMAND ${CMAKE_COMMAND} "-DPROGRAM=$<TARGET_FILE:test-prompts>"
  "-DFOLDER=${PROJECT_BINARY_DIR}" -P "${PROJECT_SOURCE_DIR}/tests/first_start.cmake")

add_executable(test-device tests/test_device.c runtime/device.c runtime/log.c)
target_include_directories(test-device PRIVATE runtime)
add_test(NAME device COMMAND test-device)

add_executable(test-game-fixes tests/test_game_fixes.c runtime/game_fixes.c)
target_include_directories(test-game-fixes PRIVATE $<TARGET_PROPERTY:runtime,INTERFACE_INCLUDE_DIRECTORIES>)
add_test(NAME game-fixes COMMAND test-game-fixes)

add_executable(test-mixer tests/test_mixer.c runtime/mixer.c)
target_include_directories(test-mixer PRIVATE runtime)
add_test(NAME mixer COMMAND test-mixer)

add_executable(test-discord tests/test_discord.c)
target_link_libraries(test-discord PRIVATE runtime)
add_test(NAME discord COMMAND test-discord)

add_executable(test-settings tests/test_settings.c)
target_link_libraries(test-settings PRIVATE runtime)
add_test(NAME settings COMMAND test-settings "${PROJECT_BINARY_DIR}/test-settings")

add_executable(test-texts tests/test_texts.c)
target_link_libraries(test-texts PRIVATE runtime)
target_compile_options(test-texts PRIVATE /utf-8)
target_compile_definitions(test-texts PRIVATE _CRT_SECURE_NO_WARNINGS)
add_test(NAME texts COMMAND test-texts)

add_executable(test-launcher tests/test_launcher.c)
target_link_libraries(test-launcher PRIVATE launcher)
target_compile_options(test-launcher PRIVATE /utf-8)
add_test(NAME launcher COMMAND test-launcher "${PROJECT_BINARY_DIR}/test-launcher"
  "${PROJECT_SOURCE_DIR}/assets/launcher/realesr-animevideov3-x4.ncnn")

add_test(NAME tools COMMAND ${Python3_EXECUTABLE} -m unittest discover -s ${PROJECT_SOURCE_DIR}/tests)
