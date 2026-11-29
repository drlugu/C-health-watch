@echo off
REM ESP-IDF helper for VS Code tasks. Usage: idf.bat <idf.py args...>
REM Example: idf.bat build   /   idf.bat -p COM3 flash   /   idf.bat -p COM3 monitor

set MSYSTEM=
set MSYSTEM_PREFIX=
set MINGW_PREFIX=
set IDF_TOOLS_PATH=D:\Espressif
set IDF_PATH=D:\Espressif\frameworks\esp-idf-v5.3.5
set IDF_PYTHON_ENV_PATH=D:\Espressif\python_env\idf5.3_py3.11_env
set "IDF_GIT_DIR=D:\Espressif\tools\idf-git\2.44.0\cmd"
set "IDF_PY_DIR=D:\Espressif\tools\idf-python\3.11.2"
set PATH=%IDF_PY_DIR%;%IDF_GIT_DIR%;%PATH%
set PYTHONUTF8=1

call "%IDF_PATH%\export.bat" >nul 2>&1

cd /d "%~dp0.."
idf.py %*
