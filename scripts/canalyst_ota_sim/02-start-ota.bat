@echo off
chcp 65001 >nul
cd /d "%~dp0"
set "PYTHONUTF8=1"
"%~dp0python32\python.exe" -u "%~dp0simulate_vendor.py" %*
echo.
pause
