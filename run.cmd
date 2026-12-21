@echo off
setlocal
cd /d "%~dp0"
where g++.exe >nul 2>nul
if errorlevel 1 if exist "%SystemDrive%\msys64\ucrt64\bin\g++.exe" set "PATH=%SystemDrive%\msys64\ucrt64\bin;%PATH%"
where mingw32-make.exe >nul 2>nul
if errorlevel 1 goto :missing

set "cmakeExe=cmake.exe"
where cmake.exe >nul 2>nul
if not errorlevel 1 goto :build
set "finder=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%finder%" goto :missing
for /f "usebackq delims=" %%i in (`"%finder%" -latest -products * -find Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`) do set "cmakeExe=%%i"
if not exist "%cmakeExe%" goto :missing

:build
"%cmakeExe%" -S . -B build/console -G "MinGW Makefiles" -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
if errorlevel 1 exit /b 1
"%cmakeExe%" --build build/console --target pixelforge --parallel 4
if errorlevel 1 exit /b 1
build\console\pixelforge.exe %*
exit /b %errorlevel%

:missing
echo Install CMake and the MSYS2 UCRT64 GCC and MinGW Make tools, or see README.md for the Visual Studio build.
exit /b 1
