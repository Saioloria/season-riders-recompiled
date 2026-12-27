find_package(OpenGL REQUIRED)
find_package(Threads REQUIRED)
include(cmake/Dependencies.cmake)

file(GLOB prompt_pictures CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/assets/prompts/*.png" "${PROJECT_SOURCE_DIR}/assets/wheel/*.png" "${PROJECT_SOURCE_DIR}/assets/bar/*.png")
add_custom_command(OUTPUT "${PROJECT_BINARY_DIR}/prompt_files.c"
  COMMAND ${CMAKE_COMMAND} "-DFOLDER=${PROJECT_SOURCE_DIR}/assets" "-DOUTPUT=${PROJECT_BINARY_DIR}/prompt_files.c" -P "${PROJECT_SOURCE_DIR}/cmake/Embed.cmake"
  DEPENDS ${prompt_pictures} cmake/Embed.cmake)
file(GLOB shaders CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/launcher/shaders/*")
add_custom_command(OUTPUT "${PROJECT_BINARY_DIR}/shader_files.c"
  COMMAND ${CMAKE_COMMAND} "-DFOLDER=${PROJECT_SOURCE_DIR}/launcher/shaders" "-DOUTPUT=${PROJECT_BINARY_DIR}/shader_files.c" -P "${PROJECT_SOURCE_DIR}/cmake/EmbedText.cmake"
  DEPENDS ${shaders} cmake/EmbedText.cmake)

enable_testing()
add_subdirectory(recomp)

file(GLOB launcher_sources CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/launcher/*.c")
list(REMOVE_ITEM launcher_sources "${PROJECT_SOURCE_DIR}/launcher/platform_windows.c" "${PROJECT_SOURCE_DIR}/launcher/engine_none.c")
add_executable(season-riders-launcher ${launcher_sources} "${PROJECT_BINARY_DIR}/prompt_files.c" "${PROJECT_BINARY_DIR}/shader_files.c"
  runtime/controls.c runtime/device.c runtime/gamepad.c runtime/hash.c runtime/images.c runtime/log.c runtime/options.c runtime/pack_names.c runtime/prompt_pictures.c runtime/settings.c
  runtime/texture_file.c runtime/texture_key.c runtime/words.c)
target_include_directories(season-riders-launcher PRIVATE launcher runtime recomp)
target_include_directories(season-riders-launcher SYSTEM PRIVATE ${STB_DIR})
target_compile_definitions(season-riders-launcher PRIVATE SR_VERSION="${SR_VERSION}" SR_COMMITTED=${SR_COMMITTED}LL GL_SILENCE_DEPRECATION)
target_compile_options(season-riders-launcher PRIVATE -Wall -Wextra -Werror -Wno-missing-field-initializers -Wno-unknown-pragmas
  $<$<C_COMPILER_ID:GNU>:-Wno-format-truncation>)
target_link_libraries(season-riders-launcher PRIVATE recomp SDL3::SDL3 OpenGL::GL Threads::Threads m)
set_target_properties(season-riders-launcher PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/$<CONFIG>" C_EXTENSIONS ON)
add_custom_command(TARGET season-riders-launcher POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${PROJECT_SOURCE_DIR}/assets/launcher" "$<TARGET_FILE_DIR:season-riders-launcher>/launcher")
