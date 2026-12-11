@echo off
setlocal
cd /d "%~dp0"
py -3.12 source\distribution\converter\app.py
if errorlevel 1 (
  echo.
  echo See SETUP.txt. The Windows executable from Releases does not require Python.
  pause
)
