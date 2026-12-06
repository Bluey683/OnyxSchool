cmake_minimum_required(VERSION 3.20)
project(OnyxSchool_WindowsDesktop VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
find_package(OpenGL REQUIRED)

# SDL2_ttf is optional: gameplay still runs if the package is absent,
# but the in-game text overlay/chat renderer is disabled.
pkg_check_modules(SDL2_TTF QUIET IMPORTED_TARGET SDL2_ttf)
find_package(Vulkan QUIET)
find_package(PNG QUIET)
find_package(assimp QUIET)

add_executable(OnyxSchool WIN32 src/main.cpp)
# SDL's pkg-config metadata on MSYS2 includes SDL2main where needed.
target_link_libraries(OnyxSchool PRIVATE PkgConfig::SDL2 OpenGL::GL)

if(TARGET PkgConfig::SDL2_TTF)
  target_link_libraries(OnyxSchool PRIVATE PkgConfig::SDL2_TTF)
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_TTF=1)
else()
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_TTF=0)
endif()

if(Vulkan_FOUND)
  target_link_libraries(OnyxSchool PRIVATE Vulkan::Vulkan)
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_VULKAN=1)
else()
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_VULKAN=0)
endif()

if(PNG_FOUND)
  target_link_libraries(OnyxSchool PRIVATE PNG::PNG)
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_PNG=1)
else()
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_PNG=0)
endif()

if(assimp_FOUND)
  if(TARGET assimp::assimp)
    target_link_libraries(OnyxSchool PRIVATE assimp::assimp)
  elseif(TARGET assimp)
    target_link_libraries(OnyxSchool PRIVATE assimp)
  endif()
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_ASSIMP=1)
else()
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_ASSIMP=0)
endif()

if(WIN32)
  target_link_libraries(OnyxSchool PRIVATE d3d11 d3d12 dxgi d3dcompiler ws2_32 psapi)
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_D3D11=1 ONYX_HAS_D3D12=1)
  target_compile_definitions(OnyxSchool PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(OnyxSchool PRIVATE -Wall -Wextra -Wpedantic)
endif()

install(TARGETS OnyxSchool RUNTIME DESTINATION bin)
