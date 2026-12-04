@echo off
rem Native Windows build of the PW server - needs MSYS2 (https://www.msys2.org)
rem with: pacman -S mingw-w64-i686-gcc mingw-w64-i686-cmake mingw-w64-i686-ninja
rem       mingw-w64-i686-openssl mingw-w64-i686-libxml2 mingw-w64-i686-pcre2 mingw-w64-i686-python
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
echo [build] OK - binaries in %BUILD_DIR%\bin
