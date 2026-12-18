@echo off
rem Builds foo_enhancements.dll (32 and 64-bit) and packs dist\foo_enhancements.fb2k-component.
rem Needs Visual Studio 2022 or newer (or its free Build Tools) with C++. The foobar2000 SDK is in sdk\.
setlocal
cd /d "%~dp0"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe`) do set "MSBUILD=%%i"
if not defined MSBUILD (
  echo Visual Studio with C++ wasn't found.
  echo Install the free Build Tools with this command, then run build.cmd again:
  echo   winget install Microsoft.VisualStudio.2022.BuildTools --override "--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
  pause
  exit /b 1
)
"%MSBUILD%" src\foo_enhancements.vcxproj /m /v:m /p:Configuration=Release /p:Platform=x64 /p:SolutionDir="%~dp0\" || goto :fail
"%MSBUILD%" src\foo_enhancements.vcxproj /m /v:m /p:Configuration=Release /p:Platform=Win32 /p:SolutionDir="%~dp0\" || goto :fail
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0package.ps1"
exit /b 0
:fail
echo Build failed.
exit /b 1
