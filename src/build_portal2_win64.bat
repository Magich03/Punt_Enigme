@echo off
call "%~dp0createpuntprojects.bat" --platform x64 %*
exit /b %errorlevel%
