@echo off
cd /d "%~dp0\.."
REM Add --opencv (and set OPENCV_DIR) to enable OpenCV:  premake5 --opencv vs2022
premake5 vs2022
pause
