@echo off
chcp 65001 >nul
set "PYTHONUTF8=1"
cd /d "%~dp0"
call setup.bat
if errorlevel 1 goto end
".venv\Scripts\python.exe" -u simulate.py --list
:end
echo.
pause
