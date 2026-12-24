@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\setup\setup.ps1" %*
pause
