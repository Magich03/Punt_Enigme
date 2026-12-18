@echo off
setlocal
cd /d "%~dp0"
set "PYTHON=%~dp0devtools\python\python.exe"
if not exist "%PYTHON%" (echo ERROR: Missing devtools\python\python.exe & exit /b 1)
if not exist "%~dp0devtools\cmake\bin\cmake.exe" (echo ERROR: Missing devtools\cmake\bin\cmake.exe & exit /b 1)
call "%~dp0build_vpc.bat"
if errorlevel 1 exit /b 1
"%PYTHON%" -B "%~dp0devtools\punt\generate_projects.py" %*
exit /b %errorlevel%
