# Physics Simulator — Thermal Lab

A C++ physics project with two parts:

1. **Thermal Lab (main project).** A kinetic-theory simulation of a 2D gas of hard disks, written from scratch with no physics engine. From nothing but elastic collisions it reproduces the Maxwell–Boltzmann distribution, the ideal gas law and its high-density corrections, entropy growth in a free expansion, and the adiabatic law. Every result is checked against theory and the errors are quantified. **The full write-up is in [REPORT.md](REPORT.md).**
2. **Mechanics sandbox (original project).** An interactive Box2D playground with shapes, ropes, rigid and pulley joints, and gravity.

![Equation of state](figures/e3_equation_of_state.png)

## Repository layout

```
thermal/
  gas.hpp, gas.cpp        custom hard-disk gas engine (no Box2D)
  experiments.cpp         headless runner for experiments E1–E6 -> data/*.csv
  thermal_gui.cpp         interactive Thermal Lab (SFML + ImGui)
web/index.html            browser version of the Thermal Lab (open directly, or host with GitHub Pages)
analysis/make_plots.py    plots + fitted numbers -> figures/
data/                     CSV output of the experiments (committed, reproducible)
figures/                  labelled figures + summary.txt
REPORT.md                 final report (problem, method, results, error analysis)

main.cpp, physics.*, shapes.hpp, sidepanel.*, uidesign.hpp, collisionlisterner.*
                          original Box2D mechanics sandbox
imgui/                    Dear ImGui + ImGui-SFML (bundled)
resources/                fonts, textures
CMakeLists.txt            cross-platform build (Windows / macOS / Linux)
ConsoleApplication1.sln   original Visual Studio solution (sandbox only)
```

## Build

You need a C++17 compiler and CMake. The GUIs also need **SFML 2.5 or 2.6** (not SFML 3), and the sandbox needs **Box2D 2.4**. The experiment runner needs nothing else.

| OS | Install dependencies |
|---|---|
| Ubuntu / Debian | `sudo apt install cmake libsfml-dev libbox2d-dev` |
| macOS (Homebrew) | `brew install cmake sfml@2 box2d` |
| Windows (vcpkg) | `vcpkg install sfml box2d` then add `-DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake` |

```bash
cmake -S . -B build
cmake --build build --config Release
```

This produces:

| Program | What it is |
|---|---|
| `thermal_experiments` | runs all experiments and writes CSVs (about 3 minutes) |
| `thermal_lab` | interactive gas simulation |
| `PhysicsSim` | original mechanics sandbox |

If SFML is missing, only `thermal_experiments` is built.

## Reproduce the results

```bash
./build/thermal_experiments data          # or: ./build/thermal_experiments data e3   (one experiment)
pip install numpy matplotlib
python3 analysis/make_plots.py data figures
cat figures/summary.txt
```

## Thermal Lab controls

| Control | Effect |
|---|---|
| N, radius, box size, initial kT, **Reset** | set up a new gas |
| *All same speed* | start far from equilibrium and watch the histogram become Maxwell–Boltzmann (E1) |
| *Free expansion* | start with the gas in the left half and watch S/Nk rise by ln 2 (E4) |
| **Piston speed** | compress (negative) or expand (positive) the gas (E5) |
| **Heat / Cool** | rescale all velocities |
| Measurements | live T, P (measured vs ideal vs hard-disk EOS), Z, piston work, speed histogram vs theory |
| **Start logging** | write a time series to `thermal_log.csv` |
| Space | pause |

## Mechanics sandbox controls

| Action | Effect |
|---|---|
| MENU button | open the side panel (shapes, joints, gravity, save/restore state) |
| Left-click + drag | move a shape |
| Right-click | cancel joint creation |
