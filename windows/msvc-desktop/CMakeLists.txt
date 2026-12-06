cmake_minimum_required(VERSION 4.2)
project(OnyxSchool VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SDL2 CONFIG REQUIRED)
find_package(OpenGL REQUIRED)
find_package(SDL2_ttf CONFIG QUIET)
find_package(assimp CONFIG QUIET)
find_package(PNG CONFIG QUIET)
find_package(Vulkan QUIET)

add_executable(OnyxSchool WIN32
  ../desktop-mingw/src/main.cpp
)

if(TARGET SDL2::SDL2main)
  target_link_libraries(OnyxSchool PRIVATE SDL2::SDL2main)
endif()
target_link_libraries(OnyxSchool PRIVATE
  SDL2::SDL2
  OpenGL::GL
  ws2_32
  psapi
  d3d11
  d3d12
  dxgi
  d3dcompiler
)

if(TARGET SDL2_ttf::SDL2_ttf)
  target_link_libraries(OnyxSchool PRIVATE SDL2_ttf::SDL2_ttf)
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_TTF=1)
else()
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_TTF=0)
endif()

if(TARGET assimp::assimp)
  target_link_libraries(OnyxSchool PRIVATE assimp::assimp)
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_ASSIMP=1)
elseif(TARGET assimp)
  target_link_libraries(OnyxSchool PRIVATE assimp)
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_ASSIMP=1)
else()
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_ASSIMP=0)
endif()

if(TARGET PNG::PNG)
  target_link_libraries(OnyxSchool PRIVATE PNG::PNG)
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_PNG=1)
else()
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_PNG=0)
endif()

if(Vulkan_FOUND)
  target_link_libraries(OnyxSchool PRIVATE Vulkan::Vulkan)
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_VULKAN=1)
else()
  target_compile_definitions(OnyxSchool PRIVATE ONYX_HAS_VULKAN=0)
endif()

target_compile_definitions(OnyxSchool PRIVATE
  WIN32_LEAN_AND_MEAN
  NOMINMAX
  _WIN32_WINNT=0x0A00
  ONYX_HAS_D3D11=1
  ONYX_HAS_D3D12=1
)
if(MSVC)
  target_compile_options(OnyxSchool PRIVATE /W4 /permissive- /EHsc /utf-8)
endif()

install(TARGETS OnyxSchool RUNTIME DESTINATION bin)
