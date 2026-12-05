@echo off
rem Native Windows build of the PW server - needs MSYS2 (https://www.msys2.org)
rem and the packages installed by win32\setup-msys2.bat
setlocal
if "%MSYS2_ROOT%"=="" set MSYS2_ROOT=C:\msys64
if not exist "%MSYS2_ROOT%\mingw32\bin\g++.exe" (
  echo [build] MSYS2 MINGW32 toolchain not found in %MSYS2_ROOT%.
  echo         Run win32\setup-msys2.bat first, or set MSYS2_ROOT.
  exit /b 1
)
set PATH=%MSYS2_ROOT%\mingw32\bin;%MSYS2_ROOT%\usr\bin;%PATH%
set BUILD_DIR=%~dp0build-win32
if "%BUILD_TYPE%"=="" set BUILD_TYPE=RelWithDebInfo
cmake -S "%~dp0." -B "%BUILD_DIR%" -G Ninja -DCMAKE_BUILD_TYPE=%BUILD_TYPE% || exit /b 1
cmake --build "%BUILD_DIR%" %* || exit /b 1
echo.
echo [build] OK - server ready in %BUILD_DIR%\dist (see docs\TUTORIAL.md)
