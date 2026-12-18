@echo off
call "%~dp0createpuntprojects.bat" --platform Win32 %*
exit /b %errorlevel%
