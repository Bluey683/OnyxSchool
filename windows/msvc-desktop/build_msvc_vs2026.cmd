@echo off
setlocal
cd /d "%~dp0"

where cmake >nul 2>nul
if errorlevel 1 (
  echo ERROR: CMake 4.2 or newer is required.
  exit /b 1
)
if not defined VCPKG_ROOT (
  echo ERROR: Set VCPKG_ROOT to your vcpkg installation folder.
  echo Example: set VCPKG_ROOT=C:\dev\vcpkg
  exit /b 1
)
if not exist "%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake" (
  echo ERROR: vcpkg.cmake was not found under VCPKG_ROOT.
  exit /b 1
)

cmake -S . -B build-vs2026 -G "Visual Studio 18 2026" -A x64 ^
  -DCMAKE_TOOLCHAIN_FILE="%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake" ^
  -DVCPKG_TARGET_TRIPLET=x64-windows
if errorlevel 1 exit /b %errorlevel%

cmake --build build-vs2026 --config Release --parallel
if errorlevel 1 exit /b %errorlevel%

echo.
echo Build complete: build-vs2026\Release\OnyxSchool.exe
endlocal
