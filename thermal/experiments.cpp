/*
 * thermal/experiments.cpp — headless experiment runner.
 *
 * Runs the custom hard-disk gas (gas.hpp) under varying parameters and writes CSV files
 * to the directory given on the command line (default: data/). The plots and analysis are
 * made from these files by analysis/make_plots.py.
 *
 *   E1  Relaxation to Maxwell–Boltzmann + Boltzmann H-theorem (velocity entropy vs time)
 *   E2  Ideal gas law: pressure vs temperature at fixed N, A
 *   E3  Equation of state: compressibility Z vs packing fraction, vs Henderson hard-disk EOS
 *   E4  Free (Joule) expansion: coarse-grained entropy rises by N k ln 2, temperature unchanged
 *   E5  Adiabatic compression with a moving piston: T A = const (gamma = 2 in 2D), first law
 *   E6  Numerical error: energy conservation and time-step convergence of Z
 *   E7  Exact event-driven dynamics (edmd.hpp): where does the high-density gap in E3 come from?
 *
 * Usage:  thermal_experiments [output_dir=data] [all|e1|e2|e3|e4|e5|e6|e7]
 *
 * Build:  see CMakeLists.txt (target thermal_experiments), or
 *         g++ -O2 -std=c++17 thermal/gas.cpp thermal/edmd.cpp thermal/experiments.cpp -o thermal_experiments
 */
#include "edmd.hpp"
#include "gas.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

using namespace thermal;
static constexpr double PI = 3.14159265358979323846;

static FILE* openCsv(const std::string& dir, const std::string& name, const char* header) {
    FILE* f = std::fopen((dir + "/" + name).c_str(), "w");
    if (!f) { std::perror(name.c_str()); std::exit(1); }
    std::fprintf(f, "%s\n", header);
    return f;
}

// Box side that gives packing fraction eta (w.r.t. accessible area) for N disks of radius 1.
static double sideForEta(int N, double eta) { return std::sqrt(N * PI / eta) + 2.0; }

// Run for a total time, measuring pressure in nBlocks blocks; returns mean and standard error.
static void measurePressure(HardDiskGas& g, double dt, double total, int nBlocks, double& mean, double& sem) {
    std::vector<double> blocks;
    const int stepsPerBlock = static_cast<int>(total / nBlocks / dt);
    for (int b = 0; b < nBlocks; ++b) {
        g.resetPressure();
        for (int s = 0; s < stepsPerBlock; ++s) g.step(dt);
        blocks.push_back(g.measuredPressure());
    }
    mean = 0;
    for (double x : blocks) mean += x;
    mean /= nBlocks;
    double var = 0;
    for (double x : blocks) var += (x - mean) * (x - mean);
    var /= (nBlocks - 1);
    sem = std::sqrt(var / nBlocks);
}

// ---------------------------------------------------------------------------
static void e1_maxwell(const std::string& dir) {
    std::puts("E1: relaxation to Maxwell-Boltzmann ...");
    GasParams p;
    p.N = 2000; p.Lx = p.Ly = sideForEta(p.N, 0.05); p.kT = 1.0; p.seed = 1;
    HardDiskGas g(p, InitVelocity::UniformSpeed);
    const double dt = 0.02;

    FILE* fh = openCsv(dir, "e1_entropy_vs_time.csv", "t,H_velocity,H_maxwell_theory,kT,collisions_per_particle");
    const double Hth = std::log(2 * PI * std::exp(1.0) * p.kT / p.mass);
    std::vector<double> speeds;
    const double tEnd = 300, tSample = 150;
    int k = 0;
    while (g.time() < tEnd) {
        if (k % 25 == 0)
            std::fprintf(fh, "%.3f,%.6f,%.6f,%.6f,%.4f\n", g.time(), g.velocityEntropy(), Hth, g.temperature(),
                         2.0 * g.collisionCount() / p.N);
        if (g.time() > tSample && k % 250 == 0)
            for (const auto& q : g.particles()) speeds.push_back(std::hypot(q.vx, q.vy));
        g.step(dt);
        ++k;
    }
    std::fclose(fh);

    // Initial (delta-function) and final speed histograms vs theory.
    FILE* fs = openCsv(dir, "e1_speed_histogram.csv", "v_center,pdf_simulated,pdf_maxwell_2d,count");
    const int bins = 40; const double vmax = 4.0, w = vmax / bins;
    std::vector<int> h(bins, 0);
    for (double v : speeds) { int b = static_cast<int>(v / w); if (b < bins) ++h[b]; }
    for (int b = 0; b < bins; ++b) {
        const double vc = (b + 0.5) * w;
        std::fprintf(fs, "%.4f,%.6f,%.6f,%d\n", vc, h[b] / (speeds.size() * w), maxwellSpeedPDF2D(vc, p.kT), h[b]);
    }
    std::fclose(fs);
}

// ---------------------------------------------------------------------------
static void e2_pressure_vs_T(const std::string& dir) {
    std::puts("E2: pressure vs temperature ...");
    FILE* f = openCsv(dir, "e2_pressure_vs_T.csv", "kT,P_sim,P_err,P_ideal,P_henderson,eta");
    for (double T : {0.25, 0.5, 1.0, 2.0, 3.0, 4.0, 5.0}) {
        GasParams p; p.N = 500; p.Lx = p.Ly = 200; p.kT = T; p.seed = 100 + static_cast<unsigned>(T * 10);
        HardDiskGas g(p, InitVelocity::Maxwell);
        const double dt = 0.02 / std::sqrt(T);                // keep displacement per step fixed
        for (int s = 0; s < static_cast<int>(50 / std::sqrt(T) / dt); ++s) g.step(dt);  // equilibrate
        double P, err;
        measurePressure(g, dt, 1500 / std::sqrt(T), 10, P, err);
        const double A = g.accessibleArea(), eta = p.N * PI / A;
        std::fprintf(f, "%.3f,%.8f,%.8f,%.8f,%.8f,%.4f\n", g.temperature(), P, err, p.N * g.temperature() / A,
                     hendersonZ(eta) * p.N * g.temperature() / A, eta);
    }
    std::fclose(f);
}

// ---------------------------------------------------------------------------
static void e3_eos(const std::string& dir) {
    std::puts("E3: equation of state Z(eta) ...");
    FILE* f = openCsv(dir, "e3_Z_vs_eta.csv", "eta,Z_sim,Z_err,Z_henderson,Z_ideal,Z_vdw2d");
    for (double eta : {0.02, 0.05, 0.1, 0.15, 0.2, 0.25, 0.3, 0.35, 0.4, 0.45, 0.5}) {
        GasParams p; p.N = 500; p.Lx = p.Ly = sideForEta(p.N, eta); p.kT = 1.0; p.seed = 200 + static_cast<unsigned>(eta * 100);
        HardDiskGas g(p, InitVelocity::Maxwell);
        const double dt = 0.005;
        for (int s = 0; s < static_cast<int>(100 / dt); ++s) g.step(dt);
        double P, err;
        measurePressure(g, dt, 600, 10, P, err);
        const double A = g.accessibleArea(), e = p.N * PI / A;
        const double Z = P * A / (p.N * g.temperature());
        // 2D van der Waals with excluded area b = 2 pi r^2 per pair-half (second virial coefficient), no attraction
        const double zvdw = 1.0 / (1.0 - 2.0 * e);
        std::fprintf(f, "%.4f,%.6f,%.6f,%.6f,1.0,%.6f\n", e, Z, err * A / (p.N * g.temperature()), hendersonZ(e),
                     (2 * e < 1 ? zvdw : NAN));
    }
    std::fclose(f);
}

// ---------------------------------------------------------------------------
static void e4_free_expansion(const std::string& dir) {
    std::puts("E4: free (Joule) expansion ...");
    GasParams p; p.N = 1000; p.Lx = 400; p.Ly = 200; p.kT = 1.0; p.seed = 7;
    HardDiskGas g(p, InitVelocity::Maxwell, 0.5);   // all disks start in the left half
    FILE* f = openCsv(dir, "e4_free_expansion.csv", "t,S_spatial_per_N,S_initial,S_final_theory,kT,frac_right");
    const double S0 = g.spatialEntropy(8, 4);
    const double dt = 0.02;
    int k = 0;
    while (g.time() < 3000) {
        if (k % 250 == 0) {
            int right = 0;
            for (const auto& q : g.particles()) if (q.x > p.Lx / 2) ++right;
            std::fprintf(f, "%.3f,%.6f,%.6f,%.6f,%.6f,%.4f\n", g.time(), g.spatialEntropy(8, 4), S0, S0 + std::log(2.0),
                         g.temperature(), static_cast<double>(right) / p.N);
        }
        g.step(dt); ++k;
    }
    std::fclose(f);
}

// ---------------------------------------------------------------------------
static void e5_adiabatic(const std::string& dir) {
    std::puts("E5: adiabatic compression ...");
    FILE* f = openCsv(dir, "e5_adiabatic.csv", "piston_speed,A,kT,P_sim,KE_change,work_on_gas,TA_over_T0A0");
    for (double u : {-0.02, -0.2, -1.0}) {        // slow (quasi-static) ... fast (irreversible)
        GasParams p; p.N = 400; p.Lx = 400; p.Ly = 200; p.kT = 1.0; p.seed = 11;
        HardDiskGas g(p, InitVelocity::Maxwell);
        const double dt = 0.01;
        for (int s = 0; s < 5000; ++s) g.step(dt);   // equilibrate
        const double KE0 = g.kineticEnergy(), W0 = g.workOnGas();
        const double T0A0 = g.temperature() * g.accessibleArea();
        g.setPistonVelocity(u);
        const double window = 4.0 / std::fabs(u);    // record every 4 length units of piston travel
        g.resetPressure();
        double nextRecord = g.time() + window;
        while (g.width() > 100) {
            g.step(dt);
            if (g.time() >= nextRecord) {
                std::fprintf(f, "%.3f,%.4f,%.6f,%.8f,%.6f,%.6f,%.6f\n", u, g.accessibleArea(), g.temperature(),
                             g.measuredPressure(), g.kineticEnergy() - KE0, g.workOnGas() - W0,
                             g.temperature() * g.accessibleArea() / T0A0);
                g.resetPressure();
                nextRecord += window;
            }
        }
    }
    std::fclose(f);
}

// ---------------------------------------------------------------------------
static void e6_errors(const std::string& dir) {
    std::puts("E6: numerical error analysis ...");
    // (a) Energy and momentum conservation over a long run
    {
        GasParams p; p.N = 500; p.Lx = p.Ly = sideForEta(p.N, 0.2); p.seed = 3;
        HardDiskGas g(p, InitVelocity::Maxwell);
        const double E0 = g.kineticEnergy();
        FILE* f = openCsv(dir, "e6_energy_drift.csv", "t,rel_energy_error,collisions");
        const double dt = 0.01;
        int k = 0;
        while (g.time() < 1000) {
            if (k % 1000 == 0)
                std::fprintf(f, "%.2f,%.3e,%lld\n", g.time(), (g.kineticEnergy() - E0) / E0, g.collisionCount());
            g.step(dt); ++k;
        }
        std::fclose(f);
    }
    // (b) Time-step convergence of the measured compressibility at eta = 0.3
    {
        FILE* f = openCsv(dir, "e6_dt_convergence.csv", "dt,Z_sim,Z_err,Z_henderson,step_disp_over_r");
        for (double dt : {0.08, 0.04, 0.02, 0.01, 0.005, 0.0025}) {
            GasParams p; p.N = 500; p.Lx = p.Ly = sideForEta(p.N, 0.3); p.seed = 21;
            HardDiskGas g(p, InitVelocity::Maxwell);
            for (int s = 0; s < static_cast<int>(50 / dt); ++s) g.step(dt);
            double P, err;
            measurePressure(g, dt, 500, 10, P, err);
            const double A = g.accessibleArea(), scale = A / (p.N * g.temperature());
            std::fprintf(f, "%.4f,%.6f,%.6f,%.6f,%.4f\n", dt, P * scale, err * scale, hendersonZ(p.N * PI / A),
                         std::sqrt(2.0) * dt / p.radius);
        }
        std::fclose(f);
    }
    // (c) Statistical error of the pressure vs number of particles (expect ~ 1/sqrt(N))
    {
        FILE* f = openCsv(dir, "e6_finite_size.csv", "N,P_rel_err,Z_sim");
        for (int N : {50, 100, 200, 400, 800, 1600}) {
            GasParams p; p.N = N; p.Lx = p.Ly = sideForEta(N, 0.05); p.seed = 31 + N;
            HardDiskGas g(p, InitVelocity::Maxwell);
            const double dt = 0.02;
            for (int s = 0; s < 2500; ++s) g.step(dt);
            double P, err;
            measurePressure(g, dt, 400, 20, P, err);
            std::fprintf(f, "%d,%.6f,%.6f\n", N, err / P, P * g.accessibleArea() / (N * g.temperature()));
        }
        std::fclose(f);
    }
}


// ---------------------------------------------------------------------------
// E7: the same equation of state as E3, but with exact event-driven dynamics (no time step,
// no overlaps), in two geometries: the walled box of E3, and a periodic box (no walls) with
// the virial pressure. Separates the two candidate causes of E3's high-density gap.
static void measureZ(EventDrivenGas& g, double total, int nBlocks, double& mean, double& sem) {
    std::vector<double> blocks;
    for (int b = 0; b < nBlocks; ++b) {
        g.resetMeasurements();
        g.advanceTo(g.time() + total / nBlocks);
        blocks.push_back(g.compressibility());
    }
    mean = 0;
    for (double x : blocks) mean += x;
    mean /= nBlocks;
    double var = 0;
    for (double x : blocks) var += (x - mean) * (x - mean);
    sem = std::sqrt(var / (nBlocks - 1) / nBlocks);
}

static void e7_event_driven(const std::string& dir) {
    std::puts("E7: event-driven equation of state ...");
    FILE* f = openCsv(dir, "e7_edmd_eos.csv", "eta,Z_periodic,Z_periodic_err,Z_walls,Z_walls_err,Z_henderson,collisions_per_disk_per_time");
    for (double eta : {0.02, 0.05, 0.1, 0.15, 0.2, 0.25, 0.3, 0.35, 0.4, 0.45, 0.5, 0.55, 0.6, 0.65}) {
        GasParams p; p.N = 500; p.kT = 1.0; p.seed = 700 + static_cast<unsigned>(eta * 100);
        p.Lx = p.Ly = std::sqrt(p.N * PI / eta);                  // periodic: eta w.r.t. the full area
        EventDrivenGas per(p, Boundary::Periodic);
        per.advanceTo(100);                                        // melt the initial lattice
        const long long c0 = per.collisionCount();
        double Zp, ep;
        measureZ(per, 1000, 10, Zp, ep);
        const double rate = 2.0 * (per.collisionCount() - c0) / (p.N * 1000.0);

        double Zw = NAN, ew = NAN;
        if (eta <= 0.5 + 1e-9) {                                   // same box and convention as E3
            p.Lx = p.Ly = sideForEta(p.N, eta);
            EventDrivenGas wall(p, Boundary::Walls);
            wall.advanceTo(100);
            measureZ(wall, 1000, 10, Zw, ew);
        }
        std::fprintf(f, "%.4f,%.6f,%.6f,%.6f,%.6f,%.6f,%.4f\n", eta, Zp, ep, Zw, ew, hendersonZ(eta), rate);
        std::fflush(f);
    }
    std::fclose(f);
}

int main(int argc, char** argv) {
    const std::string dir = argc > 1 ? argv[1] : "data";
    std::filesystem::create_directories(dir);
    const std::string only = argc > 2 ? argv[2] : "all";   // e.g. "e4" to run one experiment
    if (only == "all" || only == "e1") e1_maxwell(dir);
    if (only == "all" || only == "e2") e2_pressure_vs_T(dir);
    if (only == "all" || only == "e3") e3_eos(dir);
    if (only == "all" || only == "e4") e4_free_expansion(dir);
    if (only == "all" || only == "e5") e5_adiabatic(dir);
    if (only == "all" || only == "e6") e6_errors(dir);
    if (only == "all" || only == "e7") e7_event_driven(dir);
    std::printf("All experiments written to %s/\n", dir.c_str());
    return 0;
}
