@echo off
setlocal
cd /d "%~dp0"
set "PROJECT_DIR=%CD%"
for %%I in ("%CD%\..\..") do set "WORKSPACE_DIR=%%~fI"
set "BUILD_KIND=release"
set "OUTPUT_EXE=%PROJECT_DIR%\qianlinchaguan.exe"
set "DEV_FLAGS="
if /i "%~1"=="--dev" (
    set "BUILD_KIND=dev"
    set "OUTPUT_EXE=%PROJECT_DIR%\.fordev_tools\qianlinchaguan-dev.exe"
    set "DEV_FLAGS=/DQLCG_DEV_TOOLS"
) else if not "%~1"=="" (
    echo Usage: build.bat [--dev]
    exit /b 2
)
set "BUILD_DIR=%WORKSPACE_DIR%\902temp\C11-build\%BUILD_KIND%"
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"

set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" (
    set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
)
call "%VCVARS%" >nul 2>&1
if errorlevel 1 exit /b %ERRORLEVEL%

echo [Build] Compiling resources...
rc.exe /nologo /fo "%BUILD_DIR%\app.res" "%PROJECT_DIR%\app.rc"
if errorlevel 1 (
    echo [Build] RESOURCE FAILED
    exit /b 1
)

rem Collect selected sources
type nul > "%BUILD_DIR%\sources.rsp"
for /r "%PROJECT_DIR%\src" %%F in (*.c) do (
    echo %%F | findstr /i /l "\platform\android" >nul || echo "%%F">>"%BUILD_DIR%\sources.rsp"
)
if "%BUILD_KIND%"=="dev" (
    for /r "%PROJECT_DIR%\.fordev_tools\runtime" %%F in (*.c) do echo "%%F">>"%BUILD_DIR%\sources.rsp"
)
(
    echo user32.lib
    echo gdi32.lib
    echo opengl32.lib
    echo ole32.lib
    echo windowscodecs.lib
    echo uuid.lib
    echo advapi32.lib
    echo imm32.lib
) >> "%BUILD_DIR%\sources.rsp"

set "LINK_FLAGS=/IMPLIB:"%BUILD_DIR%\qianlinchaguan.lib""
if "%BUILD_KIND%"=="release" set "LINK_FLAGS=%LINK_FLAGS% /OPT:REF /OPT:ICF"

echo [Build] Compiling %BUILD_KIND%...
pushd "%BUILD_DIR%"
cl.exe /nologo /O2 /GF /Gy /fp:precise /std:c11 /utf-8 /W3 /wd4244 /wd4305 /wd4996 /I"%PROJECT_DIR%\src" /D_CRT_SECURE_NO_WARNINGS %DEV_FLAGS% @sources.rsp "%BUILD_DIR%\app.res" /Fe:"%OUTPUT_EXE%" /link %LINK_FLAGS%
set "BUILD_EXIT=%ERRORLEVEL%"
popd
if not "%BUILD_EXIT%"=="0" (
    echo [Build] FAILED with error code %BUILD_EXIT%
    exit /b %BUILD_EXIT%
)
echo [Build] SUCCESS: %OUTPUT_EXE%
exit /b 0
