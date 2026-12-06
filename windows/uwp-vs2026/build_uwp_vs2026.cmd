@echo off
setlocal
where msbuild >nul 2>nul
if errorlevel 1 (
  echo MSBuild not found. Open the Visual Studio 2026 Developer Command Prompt.
  exit /b 2
)
msbuild OnyxSchoolUWP.sln /m /restore /p:Configuration=Release /p:Platform=x64
if errorlevel 1 exit /b %errorlevel%
echo Build finished. Check the AppPackages folder for package output.
endlocal
