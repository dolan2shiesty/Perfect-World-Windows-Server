@echo off
rem Installs the MSYS2 MINGW32 packages needed by build.bat.
rem MSYS2 itself comes from https://www.msys2.org (default folder C:\msys64).
setlocal
if "%MSYS2_ROOT%"=="" set MSYS2_ROOT=C:\msys64
if not exist "%MSYS2_ROOT%\usr\bin\pacman.exe" (
  echo [setup] MSYS2 not found in %MSYS2_ROOT%.
  echo         Install it from https://www.msys2.org or set MSYS2_ROOT.
  exit /b 1
)
"%MSYS2_ROOT%\usr\bin\pacman.exe" -S --needed --noconfirm ^
  mingw-w64-i686-gcc mingw-w64-i686-cmake mingw-w64-i686-ninja ^
  mingw-w64-i686-openssl mingw-w64-i686-pcre2 mingw-w64-i686-libiconv ^
  mingw-w64-i686-libxml2 mingw-w64-i686-sqlite3 mingw-w64-i686-zlib mingw-w64-i686-python || exit /b 1
echo.
echo [setup] OK - now run build.bat
