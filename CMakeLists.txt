cmake_minimum_required(VERSION 3.20)
project(WhatTheWaterWasTold LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  add_compile_options(/utf-8)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX)
endif()

if(MINGW)
  add_link_options(-static)  # one file, no compiler DLLs beside it
endif()

# Libraries (all vendored, so a build needs no downloads)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(USE_MSVC_RUNTIME_LIBRARY_DLL OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw EXCLUDE_FROM_ALL)

find_package(Threads REQUIRED)

add_library(third_party STATIC src/third_party.cpp)
target_include_directories(third_party SYSTEM PUBLIC
  third_party/glm third_party/glad third_party/stb third_party/miniaudio)
target_link_libraries(third_party PUBLIC Threads::Threads ${CMAKE_DL_LIBS})

# Shaders, fonts, people, surfaces and footsteps are built into the executable, so the game is one file.
file(GLOB ASSETS RELATIVE ${CMAKE_SOURCE_DIR} CONFIGURE_DEPENDS
  assets/shaders/*.glsl assets/fonts/*.ttf)
file(GLOB BLOBS RELATIVE ${CMAKE_SOURCE_DIR} CONFIGURE_DEPENDS
  assets/people/*.fig assets/people/*.jpg assets/sounds/*.wav assets/voices/*.mp3 assets/light/*.light assets/surfaces/*.jpg assets/prints/*.jpg)
set(EMBEDDED ${CMAKE_BINARY_DIR}/embedded_assets.cpp)
set(EMBEDDED_RC)
if(MSVC)
  set(EMBEDDED_RC ${EMBEDDED}.rc)
endif()
add_custom_command(OUTPUT ${EMBEDDED} ${EMBEDDED_RC}
  COMMAND ${CMAKE_COMMAND} "-DASSETS=${ASSETS}" "-DBLOBS=${BLOBS}" -DROOT=${CMAKE_SOURCE_DIR} -DOUT=${EMBEDDED}
          -P ${CMAKE_SOURCE_DIR}/cmake/embed.cmake
  DEPENDS ${ASSETS} ${BLOBS} cmake/embed.cmake VERBATIM)

# Story rules: no graphics, no window, unit tested on its own.
add_library(story STATIC src/story.cpp src/progress.cpp src/office_script.cpp src/diner_script.cpp src/gatehouse_script.cpp src/wellhouse_script.cpp src/post_script.cpp src/school_script.cpp src/meeting_script.cpp src/hale_script.cpp src/telling_script.cpp)
target_include_directories(story PUBLIC src)

add_executable(water WIN32
  src/main.cpp src/assets.cpp src/gl_util.cpp src/geometry.cpp src/place.cpp src/lightfield.cpp src/car.cpp src/furniture.cpp src/clutter.cpp src/household.cpp src/office_world.cpp src/gatehouse_world.cpp src/diner_world.cpp src/wellhouse_world.cpp src/valley.cpp src/scenery.cpp src/barriers.cpp src/ruins.cpp src/told.cpp src/street_world.cpp src/postoffice.cpp src/school_world.cpp src/meeting_world.cpp src/hale_world.cpp src/kitchen_world.cpp
  src/renderer.cpp src/ui.cpp src/audio.cpp src/game.cpp src/office.cpp src/diner.cpp src/gatehouse.cpp src/wellhouse.cpp src/school.cpp src/meetinghouse.cpp src/hale.cpp src/keepsakes.cpp src/telling.cpp src/endings.cpp src/autoplay.cpp src/edges.cpp src/figure.cpp ${EMBEDDED} ${EMBEDDED_RC})
set_target_properties(water PROPERTIES OUTPUT_NAME WhatTheWaterWasTold)
target_link_libraries(water PRIVATE story third_party glfw)
if(MSVC)
  target_link_options(water PRIVATE /ENTRY:mainCRTStartup)
elseif(NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
  target_compile_options(water PRIVATE -Wall -Wextra)
  target_compile_options(story PRIVATE -Wall -Wextra)
endif()

# Lists every line with the name its recording must have. Used by tools/voices.
add_executable(lines EXCLUDE_FROM_ALL tools/voices/lines.cpp)
target_link_libraries(lines PRIVATE story)

enable_testing()
add_executable(story_tests tests/story_tests.cpp)
target_link_libraries(story_tests PRIVATE story)
add_test(NAME story COMMAND story_tests)
