@echo off
REM Fetches third-party sources into vendor\. Requires git (and python for GLAD).
cd /d "%~dp0\.."
if not exist vendor mkdir vendor

if not exist vendor\glfw   git clone --depth 1 --branch 3.4 https://github.com/glfw/glfw.git vendor\glfw
if not exist vendor\imgui  git clone --depth 1 --branch docking https://github.com/ocornut/imgui.git vendor\imgui
if not exist vendor\implot git clone --depth 1 https://github.com/epezent/implot.git vendor\implot
if not exist vendor\stb    git clone --depth 1 https://github.com/nothings/stb.git vendor\stb
if not exist vendor\eigen  git clone --depth 1 --branch 3.4.0 https://gitlab.com/libeigen/eigen.git vendor\eigen

if not exist vendor\glm       git clone --depth 1 --branch 1.0.1 https://github.com/g-truc/glm.git vendor\glm
if not exist vendor\spdlog    git clone --depth 1 --branch v1.14.1 https://github.com/gabime/spdlog.git vendor\spdlog
if not exist vendor\pocketfft git clone --depth 1 https://github.com/mreineck/pocketfft.git vendor\pocketfft
if not exist vendor\json\nlohmann\json.hpp curl -L --create-dirs -o vendor\json\nlohmann\json.hpp https://github.com/nlohmann/json/releases/download/v3.11.3/json.hpp

if exist vendor\glad\src\glad.c goto glad_done

set PY=
python --version >nul 2>&1 && set PY=python
if not defined PY (py --version >nul 2>&1 && set PY=py)

if defined PY (
    echo Generating GLAD ^(GL 4.5 core^) with %PY%...
    %PY% -m pip install glad==0.1.36
    %PY% -m glad --generator c --profile core --api gl=4.5 --out-path vendor\glad
) else (
    echo.
    echo [!] Python not found, so GLAD was NOT generated.
    echo     Option A: winget install Python.Python.3.12  ^(then open a new terminal and re-run this script^)
    echo     Option B: go to https://glad.dav1d.de/  ^(C/C++, OpenGL, gl 4.5, Core, loader ticked^),
    echo               Generate, and copy the zip's "include" and "src" folders into vendor\glad\
)

:glad_done
if not exist vendor\glad\src\glad.c (
    echo.
    echo SETUP INCOMPLETE: vendor\glad\src\glad.c is missing.
    pause
    exit /b 1
)

echo.
echo Done. Next: scripts\Generate.bat
pause
