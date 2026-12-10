# Thermal Lab: a beginner's guide

This guide is for anyone who wants to *use* the simulator, *understand* what it shows, or *change* the code. You don't need to know thermodynamics already: each experiment says what to do, what you'll see, and why it happens.

**Contents**
1. [The idea in one minute](#1-the-idea-in-one-minute)
2. [Open the lab](#2-open-the-lab)
3. [Five experiments to try](#3-five-experiments-to-try)
4. [Reading the gauges](#4-reading-the-gauges)
5. [Building and running the C++ code](#5-building-and-running-the-c-code)
6. [How the code works](#6-how-the-code-works)
7. [Common questions](#7-common-questions)
8. [Ideas for your own extensions](#8-ideas-for-your-own-extensions)

---

## 1. The idea in one minute

A gas is a huge number of molecules flying around and bumping into each other. Thermodynamics describes it with a handful of numbers (pressure, temperature, entropy) and laws such as *PV = NkT* and "entropy never decreases".

This project asks: **if you simulate only the bumping, do those laws come out by themselves?**

The simulator moves hundreds of hard disks in a box. When two disks touch they bounce like perfect billiard balls, and that is the only rule in the code. Temperature, pressure and entropy are then *measured* from the disks, the way a real thermometer or pressure gauge would. They are never put in by hand.

## 2. Open the lab

Open `web/index.html` in a browser. Nothing to install.

* **Left:** the chamber. Each dot is a disk, coloured by speed (blue = slow, orange = fast). The yellow bar on the right is a **piston** you can push.
* **Right:** live gauges, plus a histogram of disk speeds with the theoretical curve drawn on top.
* **Buttons:** start states (*Equilibrium*, *All same speed*, *Free expansion*), *Heat* / *Cool*, *Pause* (or the <kbd>Space</kbd> key).
* **Sliders:** number of disks N, disk radius r, starting temperature, piston speed, and simulation speed.

Tip: set **Sim speed** to 10–20× for the slower experiments.

## 3. Five experiments to try

### Experiment 1: The gas law, and why it is slightly wrong

**Do:** stay on *Equilibrium* and wait about 20 seconds.

**See:** *Pressure, measured* settles near the **Hard-disk EOS** value, about 12% above the **Ideal gas** value. *Z* settles near 1.12.

**Why:** the ideal gas law *PA = NkT* (2D: area instead of volume) treats molecules as points. Real disks take up room, so each one has less free space and hits the walls more often. That raises the pressure. Henderson's formula, Z = (1 + η²/8)/(1 − η)², accounts for the disks' size, and the simulation follows it.

**Then:** press *Heat ×1.2* a few times. Pressure rises in proportion to temperature, as the gas law says. (The pressure average restarts after every change, so give it a few seconds.)

### Experiment 2: The Maxwell–Boltzmann distribution from nothing

**Do:** press *All same speed*.

**See:** every disk starts at exactly the same speed, so the histogram is a single spike. Within a second or two the bars spread out and settle onto the theory line.

**Why:** each collision shares energy unevenly between the two disks. After only about one collision per disk, the speeds take on the one distribution that can be arranged in by far the most ways: the 2D Maxwell–Boltzmann law, f(v) = (v/kT)·e^(−v²/2kT). The code knows nothing about this curve. The curve on screen is only there to compare.

### Experiment 3: Entropy and the arrow of time

**Do:** press *Free expansion*.

**See:** all disks start in the left half. *Entropy S/Nk* starts near 2.77 and climbs to about 3.44, an increase close to **ln 2 = 0.69**. It never comes back down. *Temperature* doesn't change at all.

**Why:** the gauge splits the box into 8 × 4 = 32 cells and measures how evenly the disks are spread (−Σ p ln p). Half the box means 16 usable cells (ln 16 = 2.77); the whole box means 32 (ln 32 = 3.47; finite N gives slightly less). Doubling the space available to each disk adds ln 2 of entropy per disk.

The laws of motion run equally well backwards, yet the gas never goes back into the left half. It *could*, but for 500 disks the chance is about 2⁻⁵⁰⁰: there are vastly more spread-out arrangements than bunched-up ones. That is the statistical origin of the second law. The temperature stays put because the gas did no work and received no heat.

### Experiment 4: Squeeze it, and the first law

**Do:** press *Equilibrium*, then drag **Piston speed** to −0.2.

**See:** the piston moves in, the disks speed up (more orange), and *Temperature* rises. *Work by piston* grows.

**Why:** a disk bouncing off a piston that moves towards it comes back faster, like a tennis ball off a swinging racket. That is how compression heats a gas, the same reason a bicycle pump gets warm.

Check the **first law** yourself: *Work by piston* equals N × (rise in kT). For example, with N = 500 and kT going from 1.000 to 1.556, the work is 500 × 0.556 = 278. Every bit of work becomes internal energy.

**Then:** reset and try −0.8. The gas ends **hotter** than after a slow squeeze to the same size. A fast piston drives a pressure wave and does extra work; that is an *irreversible* compression, and it creates entropy.

### Experiment 5: Crowding and jamming

**Do:** set *Disk radius* to 2.5 and *N* to 1000, then compress with the piston.

**See:** *Packing fraction η* climbs and *Z* climbs far above 1, much faster than the ideal gas would predict. The piston stops itself at **η = 0.80**.

**Why:** when disks fill most of the box, each one is caged by its neighbours and collides constantly, so the pressure shoots up. Disks can never cover more than 90.7% of a plane (hexagonal packing), and near that limit the simulation would break down, so the piston stops early. Above η ≈ 0.70 a real hard-disk system freezes into a solid, and the *Hard-disk EOS* gauge (a formula for the fluid) no longer applies.

## 4. Reading the gauges

| Gauge | What it means |
|---|---|
| **Pressure, measured** | Momentum the disks deliver to the walls, per unit wall length per unit time. Averaged since the last change; shows "…" until the first 5 time units have been measured. |
| **Z = PA / NkT** | The "compressibility factor". 1 for an ideal gas of points; above 1 means the disks' size is pushing the pressure up. |
| **Ideal gas NkT/A** | What the textbook gas law predicts for this N, T and area. |
| **Hard-disk EOS** | What Henderson's formula predicts, which includes the disks' size. Valid for the fluid, below η ≈ 0.7. |
| **Temperature kT** | Average kinetic energy per disk. In 2D each disk has two directions to move in, so total KE = NkT. |
| **Packing fraction η** | Fraction of the box area covered by disks. |
| **Entropy S/Nk** | How evenly the disks are spread over an 8 × 4 grid. Maximum ln 32 = 3.47. |
| **Work by piston** | Total energy the piston has given the gas (negative if the gas pushed the piston out). |

The speed histogram compares the measured speeds (bars) with the Maxwell–Boltzmann prediction (line) at the *current* temperature.

**Units:** disk mass, disk radius and Boltzmann's constant are all 1. Temperature is therefore an energy, and pressure in 2D is a force per unit length.

## 5. Building and running the C++ code

The browser lab uses the same algorithm as the C++ time-stepped engine. The C++ side adds the exact event-driven engine, the experiments, the self-checks and a desktop version of the lab.

```bash
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build                      # self-checks, about 2 seconds
./build/thermal_experiments data            # all experiments, about 7 minutes
./build/thermal_experiments data e7         # or just one
python3 analysis/make_plots.py data figures # figures + figures/summary.txt
```

Dependencies: a C++17 compiler and CMake for the headless programs. The desktop lab needs SFML 2.5/2.6, and the mechanics sandbox also needs Box2D 2.4 (install commands are in the README).

**Troubleshooting**

| Problem | Fix |
|---|---|
| "SFML not found: building only the headless thermal_experiments target" | Fine if you only want experiments. For the GUI, install SFML **2** (SFML 3 is not supported). On macOS: `brew install sfml@2`, then configure with `-DCMAKE_PREFIX_PATH=$(brew --prefix sfml@2)`. |
| "Box2D not found: skipping the PhysicsSim mechanics sandbox" | Install Box2D 2.4, or ignore it if you only want the Thermal Lab. |
| `make_plots.py` fails with `ModuleNotFoundError` | `pip install numpy matplotlib` |
| Fonts look plain in the web lab | The page loads Hanken Grotesk from Google Fonts. Offline it falls back to your system font; everything else works. |

## 6. How the code works

### Two engines, one gas

**Time-stepped engine** (`thermal/gas.cpp`, also in `web/index.html`). Every tick of length dt:
1. move every disk in a straight line;
2. bounce disks off the walls and add up the momentum they deliver (that gives the pressure);
3. find touching pairs with a cell list (only neighbouring cells are checked), swap the parts of their velocities along the line between their centres, and push them apart.

It is simple and fast, and it handles a moving piston. The catch: collisions are noticed only after disks overlap a little.

**Event-driven engine** (`thermal/edmd.cpp`). There are no ticks. Because disks fly in straight lines between collisions, the exact moment two of them will touch is the solution of a quadratic equation. The engine finds the earliest upcoming collision anywhere in the box, jumps straight to it, applies the bounce, and repeats. Disks never overlap and there is no dt to choose. It also offers a **periodic** box: a disk leaving the right edge comes back on the left, so there are no walls at all, and pressure is measured from the collisions themselves (the virial theorem).

Experiment E7 uses both engines together. With walls, they give the same pressure, so the time step is not a problem; without walls, the result matches theory to 0.4%. The 12% shortfall seen earlier at high density was entirely caused by the walls: disks stack in layers against a hard wall, which leaves the middle of the box less crowded than the average.

### Where to start reading

| If you want to… | Read |
|---|---|
| see the collision rule | `HardDiskGas::handleCollisions` in `thermal/gas.cpp` |
| see how collision times are solved exactly | `EventDrivenGas::predict` in `thermal/edmd.cpp` |
| see how pressure, temperature and entropy are measured | the "Measurements" section of `thermal/gas.hpp` |
| add an experiment | copy one of the `eN_...` functions in `thermal/experiments.cpp`, then add a plot in `analysis/make_plots.py` |
| change the web lab | `web/index.html` is a single file: `build()` sets up the gas, `step()` is the physics, `gauges()` updates the numbers |

## 7. Common questions

**Why is Z above 1 even at low density?**
Because the disks have size. To first order Z ≈ 1 + 2η, which at η = 0.057 is already 11% above the ideal gas; the full Henderson formula gives 12.5%.

**Why does the entropy wiggle instead of sitting still?**
With a few hundred disks the number in each cell fluctuates. The wiggles shrink like 1/√N; for a real gas (N ≈ 10²³) they are far too small to see.

**The pressure reading jumps around at first. Is that a bug?**
No. Pressure is momentum transfer averaged over time, and a few hundred disks hit the walls only so often. The gauge waits for one full measurement window, then shows a running average that settles as more windows accumulate.

**Why 2D and not 3D?**
2D is easier to draw and faster to run, and all the same physics appears. The numbers differ: in 2D the adiabatic exponent γ is 2 instead of 5/3, and the speed distribution is v·e^(−v²/2kT) instead of v²·e^(−v²/2kT).

**Is energy really conserved?**
Yes. In both engines each collision conserves energy exactly; the measured drift is about 10⁻¹⁵ (round-off). Only the piston and the Heat/Cool buttons change the energy.

## 8. Ideas for your own extensions

* **Two kinds of disk** (say red and blue), started on opposite sides: measure the entropy of mixing, and test the Gibbs paradox.
* **Gravity:** add a downward acceleration and check the barometric formula, density ∝ e^(−mgh/kT).
* **Attraction:** give disks a short-range pull (for example a square well) and look for a liquid–gas transition.
* **Bigger systems:** add a cell list to the event-driven engine so it scales past a few thousand disks, then study freezing near η ≈ 0.70.
* **Piston in the event-driven engine:** treat the moving wall as one more event type, and redo experiment E5 with exact dynamics.

Full methods, results and error analysis are in [REPORT.md](REPORT.md).
