@echo off
cd /d "%~dp0"
if exist release.json if exist update.py (
  where python >nul 2>nul && python update.py
)
app\llmblend.exe viewer.control "{\"focus\":true}"
if errorlevel 1 pause
