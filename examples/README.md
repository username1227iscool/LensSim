# Lens Simulator

Interactive camera-lens design and optical simulation for Windows (C++20, OpenGL, ImGui, Premake).

## Quick start
1. Install **Visual Studio 2022** (Desktop development with C++), **git**, **Python 3**, and **premake5** (on PATH).
2. `scripts\Setup.bat`     – fetches GLFW, Dear ImGui (docking), ImPlot, stb, Eigen, GLM, spdlog, nlohmann/json, PocketFFT; generates GLAD.
3. `scripts\Generate.bat`  – runs `premake5 vs2022`, producing `LensSimulator.sln`.
4. Open the solution, set **LensApp** as startup, build and run (Debug or Release).

Optional: `premake5 --avx2 vs2022` for AVX2 builds.
Optional OpenCV: set `OPENCV_DIR` (e.g. `C:\opencv\build`) and run `premake5 --opencv vs2022`.

## Architecture (dependency direction: top depends on bottom)

    LensApp ──► LensUI ──► LensRender ──► LensCore
                  └──────────────────────────▲
    LensTests ───────────────────────────────┘

| Project      | Source dirs                              | May use                       |
|--------------|------------------------------------------|-------------------------------|
| LensCore     | Core/, Optics/, Simulation/              | Eigen, stb, (OpenCV)          |
| LensRender   | Rendering/                               | LensCore, GLAD                |
| LensUI       | UI/                                      | LensCore, LensRender, ImGui, ImPlot |
| LensApp      | Application/                             | everything                    |
| LensTests    | tests/                                   | LensCore only                 |

**Rule:** LensCore never includes OpenGL, GLFW or ImGui headers. It computes physics and returns data;
Rendering/UI decide how to show it. This is enforced by the build: LensCore's project has no include
paths or links for those libraries.

Includes are rooted at `src/`, e.g. `#include "Optics/Rays/Ray.h"`.

## Where Stage work goes
- Stage 2: `Core/Math`, `Core/Geometry`, `Optics/Surfaces`
- Stage 3: `Optics/Refraction` (started), `Optics/LensSystem`, `Core/Materials`, `Simulation/RayTracing`
- Stage 4: `UI/Editors`, `Rendering/Viewports`, `UI/Panels`
- Stage 5: `Optics/Aberrations`, `Simulation/Analysis`
- Stage 7: `Simulation/ImageFormation`, `Simulation/Sensor`

## Dependencies
| Library | Used for | Where |
|---|---|---|
| Eigen | vectors/matrices, root solving | LensCore (+ all) |
| PocketFFT | FFT for diffraction PSFs, convolution (Stage 7) | LensCore |
| nlohmann/json | save/load lens files, presets, glass catalog | LensCore, LensUI |
| spdlog | logging to console + `lenssimulator.log` | all |
| stb_image / stb_image_write | load photos, export PNG/JPG/BMP | LensCore |
| GLM | GPU-side camera/projection matrices (Stage 6) | LensRender, LensUI |
| GLFW, GLAD, OpenGL 4.5 | window, GL loader (compute shaders for PSF accumulation) | App, Render |
| Dear ImGui (docking), ImPlot | UI, spot diagram / MTF plots | UI |
| OpenMP (`/openmp`) | parallel ray tracing loops | LensCore |
| OpenCV (optional) | resize, colour conversion, filtering | `--opencv` |
| Win32: comdlg32, ole32, shell32, dwmapi | native open/save dialogs, window chrome | App |
| Inno Setup (external tool) | Windows installer: `installer/LensSimulator.iss` | Stage 8 |

Candidates if you need them later (not added): ImGuizmo (3D gizmos), IconFontCppHeaders, tinyexr/OpenEXR
(float HDR output), nativefiledialog-extended, Tracy (profiler), doctest/Catch2, FFTW.
