# Kinetic Theory from First Principles: a 2D Hard-Disk Gas

**Thermal Physics Final Project** — group report
Team: _Member 1_, _Member 2_, _Member 3_ (see [Contributions](#6-group-contributions))

---

## 1. Problem definition and physics framework

**Question.** If we simulate only Newton's laws for many colliding particles, with no thermodynamics put in by hand, do the laws of thermodynamics come out? Specifically, does the simulation reproduce:

1. the **Maxwell–Boltzmann** speed distribution, approached irreversibly (Boltzmann's **H-theorem**);
2. the **ideal gas law** $PA = Nk_BT$, and its breakdown at high density (hard-disk **equation of state**);
3. the **entropy** increase $\Delta S = Nk_B\ln 2$ in a free (Joule) expansion, with no temperature change;
4. the **adiabatic law** $TA^{\gamma-1} = \text{const}$ with $\gamma = 2$ in 2D, and the **first law** $\Delta U = W$;
5. with numerical and statistical errors that are understood and bounded?
6. and, when the simulation disagrees with theory, can we find out exactly why? (E7)

**System.** $N$ identical hard disks (mass $m$, radius $r$) in a rectangular box of area $A = L_x L_y$ with hard walls. The right wall can move as a piston.

| Variable | Symbol | Range used |
|---|---|---|
| Number of disks | $N$ | 50 – 2000 |
| Temperature | $k_BT$ | 0.25 – 6 |
| Packing fraction | $\eta = N\pi r^2/A$ | 0.016 – 0.5 |
| Piston speed | $u$ | 0, 0.02, 0.2, 1.0 |
| Time step | $\Delta t$ | 0.0025 – 0.08 |

**Units.** Reduced units, $m = r = k_B = 1$. Energy is in units of the initial $k_BT_0$, time in $r\sqrt{m/k_BT_0}$, and 2D pressure (force per length) in $k_BT_0/r^2$. A disk of argon ($r \approx 0.17$ nm) at 300 K would give a time unit of about 0.7 ps.

**Theory we test against.**

| Quantity | Prediction (2D) |
|---|---|
| Equipartition | $\langle KE\rangle = N k_BT$ (2 degrees of freedom) |
| Speed distribution | $f(v) = \frac{mv}{k_BT}\, e^{-mv^2/2k_BT}$ |
| Max. velocity entropy at fixed energy | $H = \ln(2\pi e\, k_BT/m)$ |
| Ideal gas | $Z \equiv PA/Nk_BT = 1$ |
| Excluded-area (van der Waals, $a=0$) | $Z = 1/(1-2\eta)$, from $B_2 = 2\pi r^2$ |
| Hard disks, Henderson (1975) | $Z = (1+\eta^2/8)/(1-\eta)^2$ |
| Free expansion $A \to 2A$ | $\Delta S = Nk_B \ln 2$, $\Delta T = 0$ |
| Reversible adiabat | $T A^{\gamma-1} = \text{const}$, $\gamma = (f+2)/f = 2$; with excluded area, $T(A - Nb) = \text{const}$ |

**Constraints.** Collisions are perfectly elastic. There are no attractive forces, no gravity and no rotation. Walls are specular. The system is isolated (microcanonical) except for work done by the piston.

---

## 2. Methodology and algorithm

All thermal physics is in `thermal/gas.hpp` / `thermal/gas.cpp`, written from scratch. **It does not use Box2D.** The original Box2D mechanics sandbox is kept as a separate program.

### 2.1 Time-stepping loop (`HardDiskGas::step`)

```
for each step of length dt:
    1. drift      x ← x + v·dt                       (exact for free flight)
    2. walls      reflect any disk past a wall; add 2m|v⊥| to the wall impulse
                  piston: reflect in the piston frame, v' = 2u − v; record work ½m(v'² − v²)
    3. collisions build cell list (cell ≥ 2r)  → only neighbouring cells checked, O(N)
                  for each overlapping pair approaching each other (v_rel · n > 0):
                       Δv = ((v_a − v_b)·n) n ;  v_a −= Δv ;  v_b += Δv
                  push the pair apart along n to remove the overlap
```

* **Why this conserves energy exactly.** For equal masses, swapping the normal components of velocity conserves both momentum and kinetic energy to round-off. The position correction does not touch velocities. Experiment E6a confirms this: $|\Delta E/E| < 2\times10^{-15}$ after 150,000 collisions.
* **Where the approximation is.** Collisions are detected only at the end of each step, so pairs overlap slightly, and a few grazing collisions are resolved late. The error is first-order in $\Delta t$ (E6b) and is kept below 0.3% by choosing $\Delta t$ so that a typical disk moves less than 3% of its radius per step.
* **Efficiency.** A uniform cell list makes each step $O(N)$. E1–E6, about $10^9$ particle-updates in total, run in under 3 minutes on one core; E7 adds about 4 minutes.

### 2.2 Exact event-driven engine (`EventDrivenGas`, used in E7)

`thermal/edmd.hpp` / `edmd.cpp` is a second, independent engine with **no time step**. Between collisions each disk moves in a straight line, so the moment two disks touch can be solved exactly:

$$|\Delta\mathbf r + \Delta\mathbf v\,t| = 2r \;\Rightarrow\; t = \frac{-b - \sqrt{b^2 - \Delta v^2(\Delta r^2 - 4r^2)}}{\Delta v^2},\qquad b = \Delta\mathbf r\cdot\Delta\mathbf v$$

The program jumps straight from one collision to the next (Alder & Wainwright, 1959). Disks never overlap, there is no $\Delta t$ to converge, and energy and momentum are conserved to round-off ($3\times10^{-14}$ in `edmd_test`).

```
repeat:
    find the disk whose next event (collision, wall, or re-check) is soonest
    move every disk to that time
    collision: swap the normal velocity components; add 2r·|Δv_n| to the virial sum
    re-predict the disks involved, and any disk whose planned partner was one of them
```

It runs in two geometries:

* **Walls**: the same box as `HardDiskGas`, with pressure from wall impulses.
* **Periodic**: no walls at all; a disk leaving one side re-enters on the other. The gas is then a sample of the bulk. Pressure comes from the **collision virial** (Clausius' virial theorem for impulsive forces):
  $$PA = KE + \frac{1}{2t}\sum_\text{collisions} 2r\,|\Delta v_n| \qquad\Rightarrow\qquad Z = 1 + \frac{\sum 2r|\Delta v_n|}{2\,KE\,t}$$
  To keep the nearest-image rule exact, each disk is re-predicted before it travels a quarter of the box, so no pair can reach a closer periodic image unseen.

Each event costs $O(N)$, which is fine for the $N = 500$ used here.

### 2.3 Measurements

| Observable | How it is measured |
|---|---|
| Temperature | $k_BT = KE/N$ (2D equipartition) |
| Pressure | $P = \sum(\text{wall impulse}) / (\text{perimeter} \times \text{time})$, the mechanical definition |
| Pressure error | Block averaging: 10–20 blocks, standard error of the block means |
| Velocity entropy | Histogram estimate of $-\int g\ln g$ for $v_x$ and $v_y$ (60 bins) |
| Spatial entropy | $-\sum_i p_i \ln p_i$ over an 8 × 4 coarse-graining grid |
| Work | Kinetic energy given to disks by the moving piston |

### 2.4 Code map

| File | Role |
|---|---|
| `thermal/gas.hpp`, `gas.cpp` | Time-stepped engine, measurements, theory functions |
| `thermal/edmd.hpp`, `edmd.cpp` | Exact event-driven engine, walls or periodic, virial pressure |
| `thermal/edmd_test.cpp` | Self-checks: energy, momentum, no overlaps, dilute-gas EOS (`ctest`) |
| `thermal/experiments.cpp` | Runs E1–E7 with varying parameters → `data/*.csv` |
| `analysis/make_plots.py` | Figures and fitted numbers → `figures/` |
| `thermal/thermal_gui.cpp` | **Thermal Lab** interactive app (SFML + ImGui) |
| `main.cpp`, `physics.cpp`, … | Original mechanics sandbox (Box2D), now cross-platform |

To reproduce everything: `cmake -B build && cmake --build build && ./build/thermal_experiments data && python3 analysis/make_plots.py`.

---

## 3. Results

### E1 — Relaxation to Maxwell–Boltzmann (H-theorem)

All 2000 disks start with **the same speed** $\sqrt{2k_BT/m}$, which is a delta-function distribution far from equilibrium.

![Speed distribution](figures/e1_maxwell_boltzmann.png)
![H-theorem](figures/e1_h_theorem.png)

* The speed histogram relaxes to the 2D Maxwell–Boltzmann curve. There is no free parameter: $T$ is fixed by energy conservation.
* The velocity entropy rises from 2.03 and levels off at **2.818**. The Maxwell maximum is 2.838. Once the known finite-sample bias of a 60-bin histogram with $N = 2000$ is subtracted (Miller–Madow, $-0.030$), the expected value is 2.808, and the simulation sits within 0.4% of it.
* Relaxation time (63% of the rise): $t \approx 5.5$, which is only **0.8 collisions per particle**. A few collisions are enough to thermalize.

### E2 — Pressure vs temperature (ideal gas law)

![P vs T](figures/e2_pressure_vs_temperature.png)

$P$ is linear in $T$: the fit $P = a\,k_BT + b$ gives $a = 0.013814$ and an intercept of $b = 3\times10^{-5}$, which is consistent with 0. The ideal-gas slope $N/A = 0.012754$ underestimates the pressure by **7.8%**, even at this low density ($\eta = 0.04$). The hard-disk EOS slope, 0.013843, agrees to **0.15%**. The disks' own area matters measurably.

### E3 — Equation of state

![EOS](figures/e3_equation_of_state.png)

| $\eta$ | $Z_\text{sim}$ | Henderson | Deviation |
|---|---|---|---|
| 0.02 | 1.047 ± 0.020 | 1.041 | +0.6% |
| 0.20 | 1.541 ± 0.008 | 1.570 | −1.9% |
| 0.30 | 1.979 ± 0.008 | 2.064 | −4.1% |
| 0.50 | 3.635 ± 0.005 | 4.125 | −11.9% |

At low density all three models agree. The excluded-area (van der Waals) form is right to first order in $\eta$ but overshoots above $\eta \approx 0.15$, because it overcounts three-body overlaps. The simulation follows Henderson's form closely and falls below it at high density. E7 pins down why.

### E4 — Free (Joule) expansion

![Free expansion](figures/e4_free_expansion_entropy.png)

1000 disks start in the left half, and the partition is removed at $t = 0$. The coarse-grained entropy rises by **0.686 $k_B$ per particle** (theory: $\ln 2 = 0.693$). The temperature does not change at all: $\Delta T = 0$ exactly, because no work is done and no heat flows. The inset shows the gas "sloshing" back and forth a few times before settling. This happens because the mean free path (about 28 $r$) is a sizeable fraction of the box, so the early expansion is partly ballistic.

### E5 — Adiabatic compression and the first law

![Adiabatic](figures/e5_adiabatic_compression.png)

The piston compresses the gas from $A \approx 78{,}000$ to $20{,}000$.

| Piston speed | Final $T$ | Excluded-area adiabat | Comment |
|---|---|---|---|
| 0.02 (slow) | 4.507 | 4.517 (−0.2%) | quasi-static, reversible |
| 0.2 | 4.401 | 4.315 (+2.0%) | nearly reversible |
| 1.0 (fast) | 6.042 | 4.517 (+34%) | irreversible heating |

* A slow compression follows the adiabat $T(A-Nb) = \text{const}$ to **0.2%**. The ideal adiabat $TA = \text{const}$ is about 10% too low at the end, because $\eta$ grows during compression and excluded area again matters.
* A fast piston ($u \approx 0.7\,v_\text{rms}$) drives a compression wave. The final temperature is 34% above the adiabat. This is the entropy-producing, irreversible route between the same two areas.
* **First law.** The work computed independently from the measured wall pressure, $-\int P\,dA$, matches the change in kinetic energy to 3% for the slow piston. For the fast piston it falls 12% short (see 4.3).

### E6 — Error analysis

![Errors](figures/e6_error_analysis.png)

See Section 4.

### E7 — Exact dynamics: where the high-density gap comes from

E3 left an open question. At $\eta = 0.5$ the simulation's $Z$ is 12% below Henderson's, and two explanations were possible:

* **(a) the time step.** Collisions detected late, and overlaps pushed apart by hand.
* **(b) the walls.** Disks form layers against hard walls, so the bulk is less dense than $N/A$.

E7 tests them separately. It re-measures the equation of state with the exact event-driven engine (no time step at all), once in the same walled box as E3 and once in a periodic box with no walls ($N = 500$, 10 blocks of $t = 100$ after melting the start lattice).

![Event-driven EOS](figures/e7_event_driven_eos.png)

| $\eta$ | Time-stepped, walls (E3) | Exact, walls | **Exact, periodic** | Henderson |
|---|---|---|---|---|
| 0.30 | 1.979 (−4.1%) | 1.985 (−3.8%) | **2.061 ± 0.002 (−0.1%)** | 2.064 |
| 0.50 | 3.635 (−11.9%) | 3.646 (−11.6%) | **4.108 ± 0.005 (−0.4%)** | 4.125 |
| 0.60 | — | — | **6.468 ± 0.005 (−1.0%)** | 6.531 |

* **Exact dynamics in the walled box give the same low pressure as the time-stepped engine** (to 0.3%). So the time step was never the cause; the time-stepped engine was right all along.
* **Remove the walls and the gap disappears.** For every density up to $\eta = 0.5$ the periodic result agrees with Henderson to better than 0.5%. The entire E3 discrepancy is the wall effect, hypothesis (b), which section 4.3 had proposed but could not prove.
* Above $\eta \approx 0.55$ a small gap opens (−1% at 0.6, −2.4% at 0.65). This is near the hard-disk freezing transition ($\eta \approx 0.70$), where Henderson's simple formula is known to lose accuracy. Slow relaxation and finite $N$ also matter there, and this data alone cannot tell these apart.

---

## 4. Interpretation and error analysis

### 4.1 Why thermodynamics emerges

Nothing statistical was put into the code. The forces are deterministic and time-reversible. Yet E1 and E4 show one-way behaviour: entropy goes up and stays up. The explanation is Boltzmann's: there are vastly more microstates that look "Maxwellian and spread out" than ones that look "all same speed" or "all on the left". With $N = 1000$, a return of the whole gas to the left half has probability $2^{-1000}$. The small fluctuations of $S(t)$ about its maximum in E1 and E4 are the visible trace of finite $N$. Their size shrinks like $1/\sqrt{N}$.

### 4.2 Departures from the ideal gas are physics, not bugs

The ideal gas law assumes point particles. Disks of radius $r$ exclude an area $2\pi r^2$ per particle, the second virial coefficient $B_2$. To first order this gives $Z \approx 1 + 2\eta$, which is the 7.8% excess pressure seen in E2 at $\eta = 0.04$. Higher-order corrections are captured by Henderson's EOS. The same excluded area changes the adiabat in E5.

### 4.3 Sources of error, quantified

| Source | Type | Size | Evidence |
|---|---|---|---|
| Round-off in collisions | numerical | $< 2\times10^{-15}$ relative energy | E6a: flat at machine precision, no drift |
| Time step (late collision detection) | numerical, systematic | $Z(\Delta t) = 1.986 - 0.91\,\Delta t$: 0.23% at $\Delta t = 0.005$ | E6b: first-order convergence, as expected for detection at fixed steps |
| Pressure sampling | statistical | 0.3–3% | Block averages. Error $\propto N^{-0.24}$ at fixed run time (E6c), matching the predicted $N^{-1/4}$: wall hits scale with perimeter $\propto \sqrt{N}$ |
| Finite box / wall layering | finite-size, systematic | −1.9% ($\eta=0.2$) to −12% ($\eta=0.5$) | At high density disks form ordered layers against hard walls. The wall region then holds more than its share of particles, so the bulk is less dense than $N/A$ and the measured $Z$ is lower. **Confirmed by E7:** exact event-driven dynamics in the same walled box reproduce the gap (−11.6% at $\eta = 0.5$), and a periodic box with the virial pressure removes it (−0.4%). |
| Histogram entropy estimator | estimator bias | −0.030 $k_B$ (E1), −0.016 (E4) | Miller–Madow bias $(M-1)/2N$. The corrected values match theory. |
| Pressure averaged over all walls (E5) | method | −3% slow, −12% fast | During compression the gas is denser near the piston than at the other walls. Averaging over all four walls underestimates the force on the piston, and this matters most when the piston is fast. |
| $\chi^2$ for Maxwell fit | — | $\chi^2 = 140$ over 40 bins | Samples are taken from snapshots that are correlated in time, so the effective number of independent samples is smaller than the raw count. The fit is visually excellent, but formal $\chi^2$ overstates the significance. |

### 4.4 Limits of the model

The model has no attraction, so there is no liquid–gas transition. It is 2D, so $\gamma = 2$ rather than the 5/3 of a 3D monatomic gas. It is classical, which is valid when the thermal de Broglie wavelength is much smaller than the spacing between particles. Adding a Lennard-Jones attraction with velocity-Verlet integration would be the natural extension to study condensation and van der Waals loops.

---

## 5. How to run

See [README.md](README.md) and the step-by-step [GUIDE.md](GUIDE.md). The interactive **Thermal Lab** reproduces every experiment live. Use "All same speed" for E1, "Free expansion" for E4, and the piston slider for E5. It can log to CSV.

---

## 6. Group contributions

_Fill in before submitting. The rubric grades equitable workload as shown in this table **and** in the Git history, so each member should commit their own part._

| Member | Contribution |
|---|---|
| _Member 1_ | e.g. hard-disk engine (`gas.cpp`), collision algorithm, energy-conservation tests |
| _Member 2_ | e.g. experiment design (`experiments.cpp`), E2/E3/E5, error analysis |
| _Member 3_ | e.g. Thermal Lab GUI, plots (`make_plots.py`), report writing, E1/E4 |

## References

1. D. Henderson, "A simple equation of state for hard discs," *Mol. Phys.* **30**, 971 (1975).
2. D. V. Schroeder, *An Introduction to Thermal Physics*, Ch. 1–3, 6 (Addison-Wesley, 2000).
3. D. C. Rapaport, *The Art of Molecular Dynamics Simulation*, 2nd ed., Ch. 3 (Cambridge, 2004).
4. G. A. Miller, "Note on the bias of information estimates" (1955), in *Information Theory in Psychology*.
5. B. J. Alder and T. E. Wainwright, "Studies in molecular dynamics. I. General method," *J. Chem. Phys.* **31**, 459 (1959).
6. J. J. Erpenbeck and W. W. Wood, "Molecular dynamics techniques for hard-core systems," in *Statistical Mechanics B*, ed. B. J. Berne (Plenum, 1977).
