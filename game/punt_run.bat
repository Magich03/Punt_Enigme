@echo off
setlocal
cd /d "%~dp0"
start "" "punt.exe" -game punt -box3d -insecure -novid -nop4 -nosteamcloud %*
