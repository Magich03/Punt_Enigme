@echo off
rem Sets PYTHON to an installed Python 3.11 or newer. Set PUNT_PYTHON to choose a specific python.exe.
set "PYTHON="
rem Looking for Python must never make the Python install manager download one.
set "PYTHON_MANAGER_AUTOMATIC_INSTALL=false"
if defined PUNT_PYTHON (
    call :try "%PUNT_PYTHON%"
    if not defined PYTHON echo ERROR: PUNT_PYTHON is not a working Python 3.11 or newer: "%PUNT_PYTHON%"
    goto done
)
for /f "delims=" %%I in ('py -3 -c "import sys; print(sys.executable)" 2^>nul') do call :try "%%I"
for /f "delims=" %%I in ('where python python3 2^>nul') do call :try "%%I"
rem Installed for this user or for everyone, without "Add python.exe to PATH".
for /d %%D in ("%LocalAppData%\Programs\Python\Python3*" "%ProgramFiles%\Python3*") do call :try "%%~D\python.exe"
if not defined PYTHON (
    echo ERROR: Python 3.11 or newer was not found.
    echo Install it from https://www.python.org/downloads/ and run this script again,
    echo or set PUNT_PYTHON to the full path of python.exe.
)
:done
if not defined PYTHON exit /b 1
exit /b 0

:try
rem Running it also rejects the Microsoft Store placeholder, which is not a real Python.
if defined PYTHON exit /b 0
if not exist "%~1" exit /b 0
"%~1" -c "import sys; sys.exit(sys.version_info < (3, 11))" >nul 2>nul
if not errorlevel 1 set "PYTHON=%~1"
exit /b 0
