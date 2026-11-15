@echo off
rem Build the Configurator with MSVC (Release) and run its tests.
rem
rem   release\build-configurator.cmd [QtDir] [BuildDir]
rem
rem QtDir defaults to C:\Qt\6.12.0\msvc2022_64, BuildDir to
rem configurator\build-msvc. The release must ship the MSVC build: only it has
rem Qt's Windows Bluetooth backend. If cl.exe is not on PATH yet (a plain
rem prompt rather than a Developer prompt or CI's msvc-dev-cmd), the newest
rem Visual Studio or Build Tools found by vswhere is loaded with vcvars64.
setlocal
set "QT_DIR=%~1"
if "%QT_DIR%"=="" set "QT_DIR=C:\Qt\6.12.0\msvc2022_64"
set "ROOT=%~dp0.."
set "BUILD_DIR=%~2"
if "%BUILD_DIR%"=="" set "BUILD_DIR=%ROOT%\configurator\build-msvc"

rem %ProgramFiles(x86)% holds a ")", which ends any (...) block it is expanded
rem in, so run vswhere from its own folder (as .\vswhere.exe: the current
rem folder may not be searched) and branch with goto.
where cl >nul 2>nul
if not errorlevel 1 goto have_msvc
pushd "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer" 2>nul || goto no_msvc
for /f "usebackq delims=" %%i in (`.\vswhere.exe -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS_DIR=%%i"
popd
if not defined VS_DIR goto no_msvc
call "%VS_DIR%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
:have_msvc

rem Qt's bundled CMake and Ninja, when present, come first.
if exist C:\Qt\Tools\CMake_64\bin set "PATH=C:\Qt\Tools\CMake_64\bin;%PATH%"
if exist C:\Qt\Tools\Ninja set "PATH=C:\Qt\Tools\Ninja;%PATH%"
rem The tests load Qt's DLLs.
set "PATH=%QT_DIR%\bin;%PATH%"

cmake -S "%ROOT%\configurator" -B "%BUILD_DIR%" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=%QT_DIR%" || exit /b 1
cmake --build "%BUILD_DIR%" || exit /b 1
ctest --test-dir "%BUILD_DIR%" --output-on-failure || exit /b 1
exit /b 0

:no_msvc
echo error: no Visual Studio with the C++ x64 tools found 1>&2
exit /b 1
