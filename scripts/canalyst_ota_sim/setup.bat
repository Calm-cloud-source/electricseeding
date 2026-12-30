@echo off
setlocal
cd /d "%~dp0"
if exist ".venv\Scripts\python.exe" goto check_deps
set "PYTHON_COMMAND=py -3"
%PYTHON_COMMAND% -c "import sys; sys.exit(0 if sys.version_info >= (3,10) else 1)" >nul 2>nul
if errorlevel 1 set "PYTHON_COMMAND=python"
%PYTHON_COMMAND% -c "import sys; sys.exit(0 if sys.version_info >= (3,10) else 1)" >nul 2>nul
if errorlevel 1 goto no_python
echo Creating local Python environment...
%PYTHON_COMMAND% -m venv ".venv"
if errorlevel 1 goto failed
:check_deps
".venv\Scripts\python.exe" -c "import canalystii, usb, libusb_package, importlib_resources" >nul 2>nul
if not errorlevel 1 exit /b 0
echo Installing included dependencies without Internet...
".venv\Scripts\python.exe" -m pip install --no-index --find-links "%~dp0wheels" -r "%~dp0requirements.txt"
if errorlevel 1 goto failed
exit /b 0
:no_python
echo Python 3.10 or newer was not found. Install 64-bit Python 3.12 with pip first.
exit /b 1
:failed
echo Setup failed. Read README.txt and check the error above.
exit /b 1
