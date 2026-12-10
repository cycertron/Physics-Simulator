# Physics Simulator: Thermal Lab

**Simulate only Newton's laws for hundreds of colliding disks, and watch thermodynamics appear on its own.**

Nothing statistical is programmed in. Out of plain elastic collisions come the Maxwell–Boltzmann distribution, the ideal gas law and its high-density corrections, entropy that only goes up, and the adiabatic law. Every result is checked against theory, with the errors measured.

**[Try it in your browser](web/index.html)** (no install) · **[Step-by-step guide](GUIDE.md)** · **[Full report](REPORT.md)**

![Equation of state](figures/e7_event_driven_eos.png)

---

## What's inside

| Part | What it is |
|---|---|
| **Web Thermal Lab** (`web/index.html`) | Interactive gas in the browser: heat it, compress it, release it into a vacuum, and watch live gauges and a speed histogram. One file, no build. |
| **Time-stepped engine** (`thermal/gas.*`) | Hard-disk gas written from scratch (no physics library). Fast, with an O(N) cell list and a movable piston. |
| **Exact event-driven engine** (`thermal/edmd.*`) | Solves for the exact moment each pair of disks touches and jumps from collision to collision. No time step and no overlaps. Runs with hard walls or a periodic (wall-free) box with virial pressure. |
| **Experiments E1–E7** (`thermal/experiments.cpp`) | Headless runs that write CSVs to `data/`, turned into figures by `analysis/make_plots.py`. |
| **Desktop Thermal Lab** (`thermal/thermal_gui.cpp`) | The interactive lab as a native SFML + ImGui app, with CSV logging. |
| **Mechanics sandbox** (`main.cpp`, …) | The original Box2D playground: shapes, ropes, rigid and pulley joints, gravity. |

## Headline results

| Experiment | Simulation | Theory |
|---|---|---|
| E1 Speeds relax from "all equal" to Maxwell–Boltzmann | velocity entropy 2.818 | 2.808 (after estimator bias) |
| E2 Pressure slope dP/dkT at η = 0.04 | 0.013814 | 0.013843 (ideal gas: 0.012754) |
| E4 Entropy gained in a free expansion | 0.686 k per disk | ln 2 = 0.693 |
| E5 Final temperature, slow adiabatic compression | 4.507 | 4.517 |
| E6 Energy error after 150,000 collisions | 2 × 10⁻¹⁵ | 0 |
| **E7** Z at η = 0.5, exact dynamics, no walls | **4.108 ± 0.005** | **4.125** (Henderson) |

**E7 in one sentence:** with hard walls both engines read 12% below theory at high density; the exact engine proves the time step was never the cause, and removing the walls brings agreement to 0.4%.

---

## Quick start

### 1. In the browser (30 seconds)

Open `web/index.html` in any modern browser. Start with the **Try these experiments** cards below the gauges; [GUIDE.md](GUIDE.md) explains what each one shows.

### 2. Build the C++ programs

You need a C++17 compiler and CMake. The experiments and tests need nothing else. The desktop GUIs also need **SFML 2.5 or 2.6** (not SFML 3), and the sandbox needs **Box2D 2.4**.

| OS | Install dependencies |
|---|---|
| macOS (Homebrew) | `brew install cmake sfml@2 box2d` |
| Ubuntu / Debian | `sudo apt install cmake libsfml-dev libbox2d-dev` |
| Windows (vcpkg) | `vcpkg install sfml box2d`, then add `-DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake` |

```bash
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build          # self-checks for the event-driven engine
```

| Program | What it does |
|---|---|
| `thermal_experiments` | runs E1–E7 and writes CSVs (about 7 minutes in total) |
| `edmd_test` | energy, momentum, no-overlap and equation-of-state checks |
| `thermal_lab` | interactive desktop gas simulation (needs SFML) |
| `PhysicsSim` | original mechanics sandbox (needs SFML and Box2D) |

If SFML is missing, only the headless programs are built. On macOS, if CMake can't find SFML 2, add `-DCMAKE_PREFIX_PATH=$(brew --prefix sfml@2)`.

### 3. Reproduce the results

```bash
./build/thermal_experiments data          # all experiments, or e.g.:  ./build/thermal_experiments data e7
pip install numpy matplotlib
python3 analysis/make_plots.py data figures
cat figures/summary.txt
```

---

## Controls

**Thermal Lab (web and desktop)**

| Control | Effect |
|---|---|
| N, disk radius, initial kT, **Reset** | set up a new gas |
| **All same speed** | start far from equilibrium; watch the histogram become Maxwell–Boltzmann (E1) |
| **Free expansion** | start with the gas in the left half; watch S/Nk rise by ln 2 (E4) |
| **Piston speed** | compress (negative) or expand (positive) the gas (E5). Stops by itself before disks jam (η = 0.8). |
| **Heat / Cool** | rescale every velocity |
| Gauges | live T, P (measured vs ideal vs hard-disk theory), Z, packing fraction, entropy, piston work |
| **Space** | pause |
| **Start logging** (desktop) | write a time series to `thermal_log.csv` |

**Mechanics sandbox**

| Action | Effect |
|---|---|
| MENU button | open the side panel (shapes, joints, gravity, save/restore state) |
| Left-click and drag | move a shape |
| Right-click | cancel joint creation |

---

## Repository layout

```
web/index.html            browser Thermal Lab (open directly, or host with GitHub Pages)
thermal/
  gas.hpp, gas.cpp        time-stepped hard-disk engine (no physics library)
  edmd.hpp, edmd.cpp      exact event-driven engine: walls or periodic, virial pressure
  edmd_test.cpp           self-checks, run by ctest
  experiments.cpp         headless runner for E1–E7  ->  data/*.csv
  thermal_gui.cpp         desktop Thermal Lab (SFML + ImGui)
analysis/make_plots.py    figures and fitted numbers  ->  figures/
data/, figures/           committed results (reproducible with the commands above)
REPORT.md                 the write-up: problem, method, results, error analysis
GUIDE.md                  beginner's guide: what to try, what it means, how the code works

main.cpp, physics.*, shapes.hpp, sidepanel.*, uidesign.hpp, collisionlisterner.*
                          original Box2D mechanics sandbox
imgui/                    Dear ImGui + ImGui-SFML (bundled)
resources/                fonts, textures
```

## Units

Reduced units throughout: disk mass m = 1, radius r = 1, Boltzmann's constant k = 1. Temperature is an energy, and 2D pressure is force per unit length. See REPORT.md §1 for what the units mean physically.
