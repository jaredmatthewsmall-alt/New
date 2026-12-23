@echo off
setlocal
cd /d "%~dp0"
if not exist .venv\ready (
  echo First run: setting up. This needs an internet connection.
  py -3 -c "import sys; sys.exit(sys.version_info < (3, 12))" || goto nopython
  py -3 -m venv .venv || goto failed
  .venv\Scripts\python -m pip install -r requirements.txt || goto failed
  echo ok> .venv\ready
)
start "" .venv\Scripts\pythonw.exe -m fmadvisor
exit /b 0

:nopython
echo Python 3.12 or newer is needed. Install it from https://www.python.org/downloads/
pause
exit /b 1

:failed
echo Setup failed. The message above says why.
pause
exit /b 1
