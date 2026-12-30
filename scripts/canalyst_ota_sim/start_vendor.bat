@echo off
chcp 65001 >nul
set "PYTHONUTF8=1"
cd /d "%~dp0"
set "PYTHON_COMMAND=py -3"
%PYTHON_COMMAND% -c "import sys,struct; sys.exit(0 if sys.version_info >= (3,10) and struct.calcsize('P') == 8 else 1)" >nul 2>nul
if errorlevel 1 set "PYTHON_COMMAND=python"
%PYTHON_COMMAND% -c "import sys,struct; sys.exit(0 if sys.version_info >= (3,10) and struct.calcsize('P') == 8 else 1)" >nul 2>nul
if errorlevel 1 goto no_python
%PYTHON_COMMAND% -u simulate_vendor.py %*
goto end
:no_python
echo Python 3.10+ 64-bit was not found. Install 64-bit Python and try again.
:end
echo.
pause
