@echo off
setlocal
cd /d "%~dp0"
python -c "import sys; sys.exit(sys.version_info < (3,10))" >nul 2>nul
if not errorlevel 1 (
    python start.py %*
    goto end
)
py -3 -c "import sys; sys.exit(sys.version_info < (3,10))" >nul 2>nul
if not errorlevel 1 (
    py -3 start.py %*
    goto end
)
echo Please install Python 3.10 or newer, or open this folder in VS Code
echo and run python start.py in a terminal with Python available.
:end
pause
