@echo off
setlocal
cd /d "%~dp0" || exit /b 1
start "" "punt_win64.exe" -game punt -box3d -insecure -novid -nop4 -nosteamcloud %*
