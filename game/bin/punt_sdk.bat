@echo off
setlocal
cd /d "%~dp0.."
if /i "%~1"=="blacksmith" goto editor
if /i "%~1"=="models" goto models
if /i "%~1"=="particles" goto particles
if /i "%~1"=="commentary" goto commentary
if /i "%~1"=="vtex" goto compile
if /i "%~1"=="vtf2tga" goto extract
if not "%~1"=="" goto help
echo PUNT SDK
echo 1. Blacksmith
echo 2. Model browser
echo 3. Particle editor
echo 4. Commentary editor
echo 5. Compile texture
echo 6. Export texture
choice /c 123456Q /n /m "Select a tool or Q to quit "
if errorlevel 7 exit /b 0
if errorlevel 6 goto extract
if errorlevel 5 goto compile
if errorlevel 4 goto commentary
if errorlevel 3 goto particles
if errorlevel 2 goto models
:editor
start "" "bin\blacksmith.exe" -game "%CD%\punt" -nop4
exit /b
:models
start "" "bin\modelbrowser.exe" -game "%CD%\punt" -nop4
exit /b
:particles
set "TOOL=pet"
goto tools
:commentary
set "TOOL=commedit"
:tools
start "" "punt.exe" -game punt -tools %TOOL% -nop4 -dev -insecure -novid -nosteamcloud -windowed -box3d
exit /b
:compile
"bin\vtex.exe" -gui
exit /b
:extract
"bin\vtf2tga.exe" -gui
exit /b
:help
echo Usage: punt_sdk.bat [blacksmith^|models^|particles^|commentary^|vtex^|vtf2tga]
exit /b 2
