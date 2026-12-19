@echo off
setlocal
cd /d "%~dp0"
call "%~dp0devtools\punt\find_python.bat"
if errorlevel 1 exit /b 1
echo Using Python: %PYTHON%
call "%~dp0build_vpc.bat"
if errorlevel 1 exit /b 1
"%PYTHON%" -B "%~dp0devtools\punt\generate_projects.py" %*
exit /b %errorlevel%
