@echo off
setlocal

rem ============================================================
rem  QtScrcpy local build (MinGW 64-bit, Qt 5.15.2)
rem  Usage:  build.bat                -> build into build-mingw
rem          build.bat <build_dir>    -> build into custom dir
rem  Output: output\x64\Release\QtScrcpy.exe
rem ============================================================

set "SRC=%~dp0"
if "%SRC:~-1%"=="\" set "SRC=%SRC:~0,-1%"

set "BUILD=%~1"
if "%BUILD%"=="" set "BUILD=%SRC%\build-mingw"

set "QT_DIR=E:\QtEnv\5.15.2\mingw81_64"
set "MINGW_DIR=E:\QtEnv\Tools\mingw1120_64"
set "CMAKE_BIN=E:\luna\CMake\cmake-4.4.4-windows-x86_64\bin"

if not exist "%CMAKE_BIN%\cmake.exe" (
  echo [ERROR] cmake not found: "%CMAKE_BIN%\cmake.exe"
  echo         edit CMAKE_BIN at the top of build.bat
  exit /b 1
)
if not exist "%QT_DIR%\bin\qmake.exe" (
  echo [ERROR] Qt not found: "%QT_DIR%"
  echo         edit QT_DIR at the top of build.bat
  exit /b 1
)
if not exist "%MINGW_DIR%\bin\g++.exe" (
  echo [ERROR] MinGW not found: "%MINGW_DIR%"
  echo         edit MINGW_DIR at the top of build.bat
  exit /b 1
)

set "PATH=%MINGW_DIR%\bin;%QT_DIR%\bin;%CMAKE_BIN%;%PATH%"

echo Source   : %SRC%
echo Build dir: %BUILD%
echo Generator: MinGW Makefiles / Release
echo.

if not exist "%BUILD%\CMakeCache.txt" (
  echo [1/2] Configuring ...
  "%CMAKE_BIN%\cmake.exe" -S "%SRC%" -B "%BUILD%" -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=%QT_DIR:\=/%
  if errorlevel 1 (
    echo [ERROR] configure failed
    exit /b 1
  )
) else (
  echo [1/2] Configure skipped, build dir already exists
)

echo [2/2] Building ...
"%CMAKE_BIN%\cmake.exe" --build "%BUILD%" --parallel 4
if errorlevel 1 (
  echo [ERROR] build failed
  exit /b 1
)

echo.
echo Done. Executable: %SRC%\output\x64\Release\QtScrcpy.exe
echo Next step for single-file package:  python "%SRC%\output\gen_evb.py"
endlocal
