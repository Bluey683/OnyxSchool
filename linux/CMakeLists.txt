cmake_minimum_required(VERSION 3.16)
project(OnyxSchool VERSION 0.3.0 LANGUAGES CXX)

option(ONYX_WSL1_COMPAT "Build using the WSL1/X11 software-rendering compatibility path" OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
find_package(OpenGL REQUIRED)

add_executable(OnyxSchool src/main.cpp)
target_link_libraries(OnyxSchool PRIVATE PkgConfig::SDL2 OpenGL::GL)

# SDL_ttf is required so menus/tutorial/HUD have real in-game text rather than only window-title text.
pkg_check_modules(SDL2_TTF REQUIRED IMPORTED_TARGET SDL2_ttf)
target_link_libraries(OnyxSchool PRIVATE PkgConfig::SDL2_TTF)

# Other features are optional and are reported through compile-time flags.
set(ONYX_HAS_TTF 1)
set(ONYX_HAS_VULKAN 0)
set(ONYX_HAS_ASSIMP 0)
set(ONYX_HAS_PNG 0)

# WSL1 has no WSLg/vGPU path. Keep the game on the SDL2 + OpenGL/X11
# route and avoid enabling optional Vulkan code in this compatibility build.
if(NOT ONYX_WSL1_COMPAT)
  find_package(Vulkan QUIET)
  if(Vulkan_FOUND)
    set(ONYX_HAS_VULKAN 1)
    target_link_libraries(OnyxSchool PRIVATE Vulkan::Vulkan)
  endif()
endif()

find_package(assimp QUIET)
if(assimp_FOUND)
  set(ONYX_HAS_ASSIMP 1)
  if(TARGET assimp::assimp)
    target_link_libraries(OnyxSchool PRIVATE assimp::assimp)
  elseif(TARGET assimp)
    target_link_libraries(OnyxSchool PRIVATE assimp)
  endif()
endif()

find_package(PNG QUIET)
if(PNG_FOUND)
  set(ONYX_HAS_PNG 1)
  target_link_libraries(OnyxSchool PRIVATE PNG::PNG)
endif()

target_compile_definitions(OnyxSchool PRIVATE
  ONYX_HAS_TTF=${ONYX_HAS_TTF}
  ONYX_HAS_VULKAN=${ONYX_HAS_VULKAN}
  ONYX_HAS_ASSIMP=${ONYX_HAS_ASSIMP}
  ONYX_HAS_PNG=${ONYX_HAS_PNG}
  ONYX_WSL1_COMPAT=$<BOOL:${ONYX_WSL1_COMPAT}>
)

target_compile_options(OnyxSchool PRIVATE -Wall -Wextra -Wpedantic)
install(TARGETS OnyxSchool RUNTIME DESTINATION bin)
