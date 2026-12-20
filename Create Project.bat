@echo off
setlocal
cd /d "%~dp0"
python -c "import subprocess, sys; sys.exit(subprocess.call([sys.executable, 'evo.py', 'new', input('Project name: ')]))"
pause
