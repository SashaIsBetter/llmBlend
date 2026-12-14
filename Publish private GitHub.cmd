@echo off
cd /d "%~dp0"
pwsh -NoProfile -File "%~dp0release\publish.ps1"
pause
