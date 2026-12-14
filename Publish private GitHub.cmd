@echo off
cd /d "%~dp0"
powershell.exe -NoProfile -File "%~dp0release\publish.ps1"
pause
