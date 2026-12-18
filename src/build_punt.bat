@echo off
setlocal
cd /d "%~dp0"
set "PLATFORM=%~1"
set "CONFIG=%~2"
if not defined PLATFORM set "PLATFORM=both"
if not defined CONFIG set "CONFIG=Release"
if /i not "%CONFIG%"=="Debug" if /i not "%CONFIG%"=="Release" goto usage
if not "%~3"=="" goto usage
if /i "%PLATFORM%"=="both" (
    if not exist "punt_win64.sln" (
        call "%~dp0createallprojects.bat"
        if errorlevel 1 exit /b 1
    )
    call "%~f0" Win32 "%CONFIG%"
    if errorlevel 1 exit /b 1
    call "%~f0" x64 "%CONFIG%"
    if errorlevel 1 exit /b 1
    exit /b 0
)
if /i "%PLATFORM%"=="x64" (
    set "PLATFORM=x64"
    set "SLN=punt_win64.sln"
) else if /i "%PLATFORM%"=="Win32" (
    set "PLATFORM=Win32"
    set "SLN=punt.sln"
) else goto usage

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo ERROR: vswhere.exe not found. Please install Visual Studio with the Desktop C++ workload.
    exit /b 1
)

set "MSBUILD="
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe`) do (
    if not defined MSBUILD set "MSBUILD=%%I"
)

if not defined MSBUILD (
    echo ERROR: Could not locate MSBuild.exe via vswhere.
    exit /b 1
)

set "GENERATE="
if not exist "%SLN%" set "GENERATE=1"
if not exist "devtools\bin\protoc.exe" set "GENERATE=1"
if not exist "devtools\bin\vpc.exe" set "GENERATE=1"
set "PROTO_DIR=%~dp0build\protobuf"
if "%PLATFORM%"=="x64" set "PROTO_DIR=%~dp0build\x64\protobuf"
if not exist "%PROTO_DIR%\libprotobuf.vcxproj" set "GENERATE=1"
if not exist "%PROTO_DIR%\CMakeCache.txt" (
    set "GENERATE=1"
) else (
    findstr /L /I /X /C:"CMAKE_CACHEFILE_DIR:INTERNAL=%PROTO_DIR:\=/%" "%PROTO_DIR%\CMakeCache.txt" >nul
    if errorlevel 1 set "GENERATE=1"
)
if defined GENERATE (
    call "%~dp0createpuntprojects.bat" --platform %PLATFORM%
    if errorlevel 1 exit /b 1
)
set "_CL_=%_CL_% /MP2"
"%MSBUILD%" "%SLN%" /p:Platform=%PLATFORM% /p:Configuration=%CONFIG% /p:PreferredToolArchitecture=x64 /m:3 /nr:false /nologo /v:minimal
exit /b %errorlevel%

:usage
echo Usage: build_punt.bat [x64^|Win32^|both] [Release^|Debug]
exit /b 2
