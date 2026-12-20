@echo off
setlocal
cd /d "%~dp0"
python evo.py build all
if errorlevel 1 echo Check the toolchain instructions in README.md.
pause
