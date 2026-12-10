"""
analysis/make_plots.py — turns the CSV output of thermal_experiments into labelled figures
and a summary of fitted numbers (figures/summary.txt).

Usage:  python3 analysis/make_plots.py [data_dir=data] [figure_dir=figures]

All quantities are in reduced units: length in disk radii r, mass in m, energy in k_B T0
(T0 = initial temperature), time in r*sqrt(m / k_B T0). Pressure in 2D is force per length,
so its unit is k_B T0 / r^2.
"""
import csv
import math
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

DATA = sys.argv[1] if len(sys.argv) > 1 else "data"
OUT = sys.argv[2] if len(sys.argv) > 2 else "figures"
os.makedirs(OUT, exist_ok=True)

# Categorical palette in fixed order (validated reference palette), plus neutral ink.
C1, C2, C3, C4, C5 = "#257de0", "#f47230", "#00b894", "#f2a600", "#6a4ce2"
INK, MUTED, GRID = "#191919", "#666666", "#e4e4e4"

plt.rcParams.update({
    "figure.figsize": (6.4, 4.2), "figure.dpi": 150, "savefig.bbox": "tight",
    "axes.spines.top": False, "axes.spines.right": False,
    "axes.edgecolor": MUTED, "axes.labelcolor": INK, "axes.titlesize": 11,
    "axes.titleweight": "bold", "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.6,
    "xtick.color": MUTED, "ytick.color": MUTED, "legend.frameon": False,
    "lines.linewidth": 2, "font.size": 9.5,
})

summary = []


def load(name):
    with open(os.path.join(DATA, name)) as f:
        rows = list(csv.DictReader(f))
    return {k: np.array([float(r[k]) if r[k] not in ("nan", "") else np.nan for r in rows]) for k in rows[0]}


def save(fig, name):
    fig.savefig(os.path.join(OUT, name))
    plt.close(fig)
    print("wrote", os.path.join(OUT, name))


# ---------------------------------------------------------------- E1 Maxwell–Boltzmann
h = load("e1_speed_histogram.csv")
fig, ax = plt.subplots()
w = h["v_center"][1] - h["v_center"][0]
ax.bar(h["v_center"], h["pdf_simulated"], width=w * 0.9, color=C1, alpha=0.75, label="Simulation (t = 150–300)")
v = np.linspace(0, 4, 300)
ax.plot(v, v * np.exp(-v ** 2 / 2), color=C2, label=r"Theory: $f(v)=\frac{mv}{kT}e^{-mv^2/2kT}$")
ax.axvline(math.sqrt(2), color=MUTED, ls="--", lw=1.2)
ax.annotate("initial state: every disk\nhas speed $\\sqrt{2kT/m}$", (math.sqrt(2), 0.55), xytext=(2.15, 0.33),
            color=MUTED, arrowprops=dict(arrowstyle="->", color=MUTED))
ax.set(xlabel=r"Speed $v$  [$\sqrt{k_BT_0/m}$]", ylabel=r"Probability density  [$\sqrt{m/k_BT_0}$]",
       title="E1  Speed distribution after relaxation (N = 2000, kT = 1)")
ax.legend(loc="upper right")
save(fig, "e1_maxwell_boltzmann.png")
# chi-square goodness of fit on bins with expected count >= 5
n_tot = h["count"].sum()
exp_c = h["pdf_maxwell_2d"] * w * n_tot
m = exp_c >= 5
chi2 = float(((h["count"][m] - exp_c[m]) ** 2 / exp_c[m]).sum())
summary.append(f"E1 Maxwell fit: chi2 = {chi2:.1f} over {m.sum()} bins (samples are correlated, so chi2 is indicative only)")

e = load("e1_entropy_vs_time.csv")
N1, bins1 = 2000, 60
mm_bias = 2 * (bins1 - 1) / (2 * N1)    # Miller–Madow bias of a histogram entropy estimate, two marginals
fig, ax = plt.subplots()
ax.plot(e["t"], e["H_velocity"], color=C1, label="Simulation: $-\\int g\\ln g$ over $v_x$ and $v_y$")
ax.axhline(e["H_maxwell_theory"][0], color=C2, ls="--", label=r"Maxwell maximum $\ln(2\pi e\,kT/m)$")
ax.axhline(e["H_maxwell_theory"][0] - mm_bias, color=C3, ls=":", label="Maxwell maximum minus finite-sample bias")
ax.set(xlabel=r"Time $t$  [$r\sqrt{m/k_BT_0}$]", ylabel=r"Velocity entropy per particle  [$k_B$]",
       title="E1  Boltzmann H-theorem: velocity entropy rises to its maximum")
ax.legend(loc="lower right")
save(fig, "e1_h_theorem.png")
Hfinal = e["H_velocity"][e["t"] > 150].mean()
summary.append(f"E1 velocity entropy: final {Hfinal:.4f}, theory {e['H_maxwell_theory'][0]:.4f}, "
               f"theory - Miller-Madow bias {e['H_maxwell_theory'][0] - mm_bias:.4f}")
tau = e["t"][np.argmax(e["H_velocity"] > e["H_velocity"][0] + 0.632 * (Hfinal - e["H_velocity"][0]))]
coll = e["collisions_per_particle"][np.argmin(abs(e["t"] - tau))]
summary.append(f"E1 relaxation time (63%): t = {tau:.1f}, i.e. about {coll:.2f} collisions per particle")

# ---------------------------------------------------------------- E2 P vs T
d = load("e2_pressure_vs_T.csv")
fig, ax = plt.subplots()
ax.errorbar(d["kT"], d["P_sim"], yerr=2 * d["P_err"], fmt="o", ms=6, color=C1, capsize=3,
            label="Simulation (±2σ)")
ax.plot(d["kT"], d["P_ideal"], color=C2, ls="--", label=r"Ideal gas $P = NkT/A$")
ax.plot(d["kT"], d["P_henderson"], color=C3, label="Hard-disk EOS (Henderson)")
slope, icept = np.polyfit(d["kT"], d["P_sim"], 1)
ax.set(xlabel=r"Temperature $k_BT$  [$k_BT_0$]", ylabel=r"Pressure $P$  [$k_BT_0/r^2$]",
       title=f"E2  Pressure vs temperature  (N = 500, A = 198², η = {d['eta'][0]:.3f})")
ax.legend(loc="upper left")
save(fig, "e2_pressure_vs_temperature.png")
A2 = 198.0 ** 2
summary.append(f"E2 linear fit P = a kT + b: a = {slope:.6f} (ideal N/A = {500 / A2:.6f}, "
               f"Henderson Z N/A = {d['P_henderson'][0] / d['kT'][0]:.6f}), b = {icept:.2e}")
summary.append(f"E2 effective Z = a A / N = {slope * A2 / 500:.4f}; ideal gas underestimates P by "
               f"{100 * (1 - d['P_ideal'] / d['P_sim']).mean():.1f}%, Henderson off by "
               f"{100 * abs(1 - d['P_henderson'] / d['P_sim']).mean():.2f}%")

# ---------------------------------------------------------------- E3 Z vs eta
z = load("e3_Z_vs_eta.csv")
fig, ax = plt.subplots()
eta = np.linspace(0, 0.5, 200)
ax.plot(eta, np.ones_like(eta), color=C2, ls="--", label="Ideal gas (Z = 1)")
ax.plot(eta[eta < 0.3], 1 / (1 - 2 * eta[eta < 0.3]), color=C5, ls=":", label="Excluded-area (van der Waals, a = 0)")
ax.plot(eta, (1 + eta ** 2 / 8) / (1 - eta) ** 2, color=C3, label="Henderson hard-disk EOS")
ax.errorbar(z["eta"], z["Z_sim"], yerr=2 * z["Z_err"], fmt="o", ms=6, color=C1, capsize=3,
            label="Simulation (±2σ)")
ax.set(xlabel=r"Packing fraction $\eta = N\pi r^2/A$", ylabel=r"Compressibility $Z = PA/Nk_BT$",
       title="E3  Equation of state of the hard-disk gas (N = 500)", ylim=(0.8, 4.4))
ax.legend(loc="upper left")
save(fig, "e3_equation_of_state.png")
for i in [0, 4, 6, 10]:
    summary.append(f"E3 eta={z['eta'][i]:.2f}: Z_sim={z['Z_sim'][i]:.3f}±{z['Z_err'][i]:.3f}, "
                   f"Henderson={z['Z_henderson'][i]:.3f}, deviation {100 * (z['Z_sim'][i] / z['Z_henderson'][i] - 1):+.1f}%")

# ---------------------------------------------------------------- E4 free expansion
f4 = load("e4_free_expansion.csv")
fig, ax = plt.subplots()
ax.plot(f4["t"], f4["S_spatial_per_N"] - f4["S_initial"], color=C1, label="Simulation (8×4 coarse-graining)")
ax.axhline(math.log(2), color=C2, ls="--", label=r"Theory $\Delta S/Nk_B = \ln 2$")
ax.set(xlabel=r"Time $t$  [$r\sqrt{m/k_BT_0}$]", ylabel=r"Entropy change per particle $\Delta S/Nk_B$",
       title="E4  Free (Joule) expansion into an empty half (N = 1000)")
ax2 = ax.inset_axes([0.55, 0.12, 0.4, 0.35])
ax2.plot(f4["t"], f4["frac_right"], color=C3, lw=1.2)
ax2.axhline(0.5, color=MUTED, ls=":", lw=1)
ax2.set_title("fraction in right half", fontsize=8, color=MUTED)
ax2.tick_params(labelsize=7)
ax.legend(loc="center right", bbox_to_anchor=(1, 0.65))
save(fig, "e4_free_expansion_entropy.png")
late = f4["t"] > 1500
summary.append(f"E4 dS/Nk (t>1500) = {(f4['S_spatial_per_N'][late] - f4['S_initial'][late]).mean():.4f} "
               f"(ln 2 = {math.log(2):.4f}); kT drift {f4['kT'].max() - f4['kT'].min():.1e} (Joule: dT = 0 for ideal gas)")

# ---------------------------------------------------------------- E5 adiabatic compression
a = load("e5_adiabatic.csv")
N5, b5 = 400, 2 * math.pi        # second-virial excluded area per disk, B2 = 2 pi r^2
fig, ax = plt.subplots()
A0 = (400 - 2) * (200 - 2)
Agrid = np.linspace(a["A"].min(), A0, 200)
ax.plot(Agrid, A0 / Agrid, color=C2, ls="--", label=r"Ideal adiabat $TA^{\gamma-1}$ = const, $\gamma = 2$")
ax.plot(Agrid, (A0 - N5 * b5) / (Agrid - N5 * b5), color=C3, label=r"Excluded-area adiabat $T(A-Nb)$ = const")
for u, col, lab in [(-0.02, C1, "slow piston, u = 0.02"), (-0.2, C4, "u = 0.2"), (-1.0, C5, "fast piston, u = 1.0")]:
    s = a["piston_speed"] == u
    ax.plot(a["A"][s], a["kT"][s], "o", ms=4, color=col, label=f"Simulation, {lab}")
ax.set(xlabel=r"Area $A$  [$r^2$]", ylabel=r"Temperature $k_BT$  [$k_BT_0$]",
       title="E5  Compression by a moving piston (N = 400)")
ax.legend(loc="upper right")
save(fig, "e5_adiabatic_compression.png")
for u in (-0.02, -0.2, -1.0):
    s = a["piston_speed"] == u
    Aend, Tend = a["A"][s][-1], a["kT"][s][-1]
    pred = (A0 - N5 * b5) / (Aend - N5 * b5)
    # first-law check: -∫P dA from the measured pressure vs the kinetic-energy change
    # each pressure is averaged over the last 4 r of piston travel, so it belongs to the window midpoint
    As, Ps = a["A"][s] + 2 * 198, a["P_sim"][s]
    W = -float(np.sum(0.5 * (Ps[1:] + Ps[:-1]) * np.diff(As)))
    dKE = a["KE_change"][s][-1] - a["KE_change"][s][0]
    summary.append(f"E5 u={u}: final T={Tend:.3f}, excluded-area adiabat predicts {pred:.3f} "
                   f"({100 * (Tend / pred - 1):+.1f}%); -∫P dA = {W:.0f} vs ΔKE = {dKE:.0f} ({100 * (W / dKE - 1):+.1f}%)")

# ---------------------------------------------------------------- E6 numerical errors
en = load("e6_energy_drift.csv")
dtc = load("e6_dt_convergence.csv")
fs = load("e6_finite_size.csv")
fig, axs = plt.subplots(1, 3, figsize=(12, 3.8))
axs[0].plot(en["t"], np.abs(en["rel_energy_error"]) + 1e-17, color=C1, label="Simulation")
axs[0].axhline(2.2e-16, color=MUTED, ls=":", lw=1, label="double-precision epsilon")
axs[0].legend(loc="upper right", fontsize=8)
axs[0].set(yscale="log", ylim=(1e-17, 1e-12), xlabel=r"Time $t$  [$r\sqrt{m/k_BT_0}$]",
           ylabel=r"$|E(t)-E_0|/E_0$", title="(a) Energy conservation, η = 0.2")
axs[1].errorbar(dtc["dt"], dtc["Z_sim"], yerr=2 * dtc["Z_err"], fmt="o", color=C1, capsize=3, label="Simulation (±2σ)")
p = np.polyfit(dtc["dt"], dtc["Z_sim"], 1, w=1 / dtc["Z_err"])
xx = np.linspace(0, 0.085, 50)
axs[1].plot(xx, np.polyval(p, xx), color=C3, label=f"linear fit, Z(dt→0) = {p[1]:.3f}")
axs[1].axhline(dtc["Z_henderson"][0], color=C2, ls="--", label="Henderson EOS")
axs[1].set(xlabel=r"Time step $\Delta t$  [$r\sqrt{m/k_BT_0}$]", ylabel="Compressibility Z",
           title="(b) Time-step convergence, η = 0.3")
axs[1].legend(loc="lower left", fontsize=8)
k, c = np.polyfit(np.log(fs["N"]), np.log(fs["P_rel_err"]), 1)
axs[2].loglog(fs["N"], fs["P_rel_err"], "o", color=C1, label="Simulation")
nn = np.array([40, 2000])
axs[2].loglog(nn, np.exp(c) * nn ** k, color=C3, label=f"fit $\\propto N^{{{k:.2f}}}$")
axs[2].loglog(nn, fs["P_rel_err"][0] * (nn / 50) ** -0.25, color=C2, ls="--", label=r"expected $\propto N^{-1/4}$")
axs[2].set(xlabel="Number of disks N", ylabel="Relative std. error of P",
           title="(c) Statistical error, fixed run time")
axs[2].legend(fontsize=8)
fig.suptitle("E6  Numerical and statistical error analysis", fontweight="bold")
fig.tight_layout()
save(fig, "e6_error_analysis.png")
summary.append(f"E6 max |dE/E| over t=1000: {np.abs(en['rel_energy_error']).max():.1e} "
               f"after {int(en['collisions'][-1])} collisions")
summary.append(f"E6 Z(dt) = {p[1]:.4f} + {p[0]:.3f} dt  (first-order in dt); at dt=0.005 the step error is "
               f"{100 * abs(p[0]) * 0.005 / p[1]:.2f}%; residual gap to Henderson {100 * (p[1] / dtc['Z_henderson'][0] - 1):+.1f}%")
summary.append(f"E6 pressure relative error scales as N^{k:.2f} (expected -0.25 since wall hits ∝ perimeter ∝ sqrt(N))")

# ---------------------------------------------------------------- E7 exact event-driven EOS
e7 = load("e7_edmd_eos.csv")
fig, axs = plt.subplots(1, 2, figsize=(12, 4.2))
eta = np.linspace(0, e7["eta"].max() + 0.02, 200)
axs[0].plot(eta, (1 + eta ** 2 / 8) / (1 - eta) ** 2, color=C3, label="Henderson hard-disk EOS")
axs[0].plot(z["eta"], z["Z_sim"], "s", ms=5, color=C4, label="E3: time-stepped, walls")
axs[0].plot(e7["eta"], e7["Z_walls"], "^", ms=5, color=C2, label="E7: exact event-driven, walls")
axs[0].plot(e7["eta"], e7["Z_periodic"], "o", ms=5, color=C1, label="E7: exact event-driven, periodic (no walls)")
axs[0].set(xlabel=r"Packing fraction $\eta = N\pi r^2/A$", ylabel=r"Compressibility $Z = PA/Nk_BT$",
           title="Equation of state, three ways (N = 500)")
axs[0].legend(loc="upper left")
dev = lambda Z, e: 100 * (Z / ((1 + e ** 2 / 8) / (1 - e) ** 2) - 1)
axs[1].axhline(0, color=C3, lw=1.5)
axs[1].plot(z["eta"], dev(z["Z_sim"], z["eta"]), "s-", ms=5, lw=1, color=C4, label="time-stepped, walls")
axs[1].plot(e7["eta"], dev(e7["Z_walls"], e7["eta"]), "^-", ms=5, lw=1, color=C2, label="exact, walls")
axs[1].errorbar(e7["eta"], dev(e7["Z_periodic"], e7["eta"]), yerr=2 * 100 * e7["Z_periodic_err"] / e7["Z_henderson"],
                fmt="o-", ms=5, lw=1, capsize=3, color=C1, label="exact, periodic (±2σ)")
axs[1].set(xlabel=r"Packing fraction $\eta$", ylabel="Deviation from Henderson  [%]",
           title="Walls, not the time step, cause the gap")
axs[1].legend(loc="lower left")
fig.suptitle("E7  Exact event-driven dynamics resolve the high-density discrepancy of E3", fontweight="bold")
fig.tight_layout()
save(fig, "e7_event_driven_eos.png")
for target in (0.3, 0.5, 0.6):
    i = int(np.argmin(abs(e7["eta"] - target)))
    j = int(np.argmin(abs(z["eta"] - target)))
    walls = (f", exact+walls {e7['Z_walls'][i]:.3f} ({dev(e7['Z_walls'][i], e7['eta'][i]):+.1f}%), "
             f"time-stepped+walls {z['Z_sim'][j]:.3f} ({dev(z['Z_sim'][j], z['eta'][j]):+.1f}%)") if not np.isnan(e7["Z_walls"][i]) else ""
    summary.append(f"E7 eta={e7['eta'][i]:.2f}: exact+periodic Z={e7['Z_periodic'][i]:.3f}±{e7['Z_periodic_err'][i]:.3f} "
                   f"({dev(e7['Z_periodic'][i], e7['eta'][i]):+.2f}% vs Henderson {e7['Z_henderson'][i]:.3f}){walls}")
ok = e7["eta"] <= 0.5 + 1e-9
summary.append(f"E7 max |deviation| from Henderson for eta <= 0.5: periodic {np.abs(dev(e7['Z_periodic'][ok], e7['eta'][ok])).max():.2f}%, "
               f"walls {np.abs(dev(e7['Z_walls'][ok], e7['eta'][ok])).max():.1f}%")

with open(os.path.join(OUT, "summary.txt"), "w") as f:
    f.write("\n".join(summary) + "\n")
print("\n".join(summary))
