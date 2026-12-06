@echo off
setlocal
where cmake >nul 2>nul || (echo CMake not found. Open MSYS2 MINGW64 shell or install CMake.& exit /b 2)
where ninja >nul 2>nul || (echo Ninja not found. Install mingw-w64-x86_64-ninja.& exit /b 2)
cmake -S "%~dp0" -B "%~dp0build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
if errorlevel 1 exit /b %errorlevel%
cmake --build "%~dp0build" --parallel
if errorlevel 1 exit /b %errorlevel%
echo Built: %~dp0build\OnyxSchool.exe
endlocal
