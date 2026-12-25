cmake_minimum_required(VERSION 3.21)
project(SeasonRidersRecompiled VERSION 0.1.0 LANGUAGES C)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "The game is a 32-bit program. Configure with: cmake --preset x86")
endif()

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(season-riders runtime/main.c)
target_compile_definitions(season-riders PRIVATE SR_VERSION="${PROJECT_VERSION}")
if(MSVC)
  target_compile_options(season-riders PRIVATE /W4 /WX /utf-8)
endif()

enable_testing()
add_test(NAME start COMMAND season-riders --version)
set_tests_properties(start PROPERTIES PASS_REGULAR_EXPRESSION "Season Riders Recompiled ${PROJECT_VERSION}")
find_package(Python3 3.11 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_test(NAME unpack COMMAND ${Python3_EXECUTABLE} -m unittest discover -s ${PROJECT_SOURCE_DIR}/tests)
endif()
