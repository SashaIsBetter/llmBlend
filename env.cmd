@echo off
cd /d "%~dp0"
call C:\BuildTools\VC\Auxiliary\Build\vcvars64.bat >nul
set "QT=C:\Qt\6.8.3\msvc2022_64"
set "TOOLS=C:\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake"
set "PATH=%TOOLS%\CMake\bin;%TOOLS%\Ninja;%QT%\bin;%PATH%"
