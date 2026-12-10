#pragma once
/*
 * thermal/gas.hpp — Custom 2D hard-disk gas (kinetic theory) engine.
 *
 * This module is written from scratch: it does NOT use Box2D or any other
 * physics engine. It models N identical hard disks of mass m and radius r in a
 * rectangular box, and measures the macroscopic (thermodynamic) quantities
 * that emerge from the microscopic dynamics.
 *
 * Units: reduced units with m = 1, k_B = 1, lengths in units of the disk
 * radius. Temperature is therefore an energy, and in 2D (2 translational
 * degrees of freedom) equipartition gives  <KE> = N k_B T.
 *
 * Algorithm (one call to step(dt)):
 *   1. Drift:      x <- x + v dt                       (explicit Euler; exact for free flight)
 *   2. Walls:      specular reflection; the momentum transferred to each wall is
 *                  accumulated, giving pressure P = (impulse) / (perimeter * time).
 *                  The right wall can move (a piston) to model compression.
 *   3. Collisions: overlapping pairs that are approaching each other exchange the
 *                  normal component of their velocity (elastic, equal mass). This
 *                  conserves momentum and kinetic energy exactly. Pairs are found
 *                  with a uniform cell list, so the cost is O(N) per step, not O(N^2).
 *
 * The time step must be small compared with the mean free time and r / v_rms;
 * the error this introduces is measured in the timestep-convergence experiment.
 */

#include <cstdint>
#include <random>
#include <vector>

namespace thermal {

struct Particle {
    double x = 0, y = 0;    // position (centre of disk)
    double vx = 0, vy = 0;  // velocity
};

struct GasParams {
    int    N      = 400;    // number of disks
    double Lx     = 200.0;  // box width  (wall-to-wall)
    double Ly     = 200.0;  // box height (wall-to-wall)
    double radius = 1.0;    // disk radius r
    double mass   = 1.0;    // disk mass m
    double kT     = 1.0;    // initial temperature (energy units)
    std::uint32_t seed = 12345;
};

enum class InitVelocity {
    Maxwell,       // draw vx, vy from Gaussians with variance kT/m (equilibrium)
    UniformSpeed   // every disk has the same speed sqrt(2kT/m), random direction (far from equilibrium)
};

class HardDiskGas {
public:
    explicit HardDiskGas(const GasParams& p,
                         InitVelocity vinit = InitVelocity::Maxwell,
                         double fillFraction = 1.0);  // fraction of box width initially occupied (0.5 = left half, for free expansion)

    // Advance the system by one time step dt.
    void step(double dt);

    // ----- Measurements -----------------------------------------------------
    double kineticEnergy() const;                // total KE = sum m v^2 / 2
    double temperature() const;                  // kT = KE / N   (2D equipartition)
    double area() const;                         // full box area Lx * Ly
    double accessibleArea() const;               // area available to disk centres: (Lx-2r)(Ly-2r)
    double packingFraction() const;              // eta = N pi r^2 / (Lx Ly)
    double time() const { return t_; }

    // Pressure measured from wall impulses since the last resetPressure().
    double measuredPressure() const;
    void   resetPressure();

    // Total momentum (should stay ~0 apart from wall exchanges)
    void momentum(double& px, double& py) const;

    // Coarse-grained spatial entropy  S/(N k_B) = -sum_i p_i ln p_i  over an nx * ny grid,
    // measured relative to the full box (so a uniform gas gives ln(nx*ny)).
    double spatialEntropy(int nx, int ny) const;

    // Velocity-space entropy estimated from the marginal histograms of vx and vy:
    // H = -int g(vx) ln g(vx) dvx - int g(vy) ln g(vy) dvy.
    // For a Maxwell distribution this equals ln(2 pi e kT / m), its maximum value at fixed energy.
    double velocityEntropy(int bins = 60) const;

    // ----- Control ----------------------------------------------------------
    // Move the right wall (piston). Positive velocity expands the box.
    void   setPistonVelocity(double u) { pistonU_ = u; }
    double pistonVelocity() const { return pistonU_; }
    double width() const { return p_.Lx; }
    double height() const { return p_.Ly; }

    // Rescale all velocities so the temperature becomes kT (simple thermostat used for set-up).
    void setTemperature(double kT);

    // Work done ON the gas by the moving piston since construction (first-law bookkeeping).
    double workOnGas() const { return workOnGas_; }

    const std::vector<Particle>& particles() const { return parts_; }
    const GasParams& params() const { return p_; }
    long long collisionCount() const { return collisions_; }

private:
    void handleWalls(double dt);
    void handleCollisions();

    GasParams p_;
    std::vector<Particle> parts_;
    std::mt19937 rng_;
    double t_ = 0.0;

    // pressure accumulators
    double wallImpulse_ = 0.0;   // total |momentum| delivered to all four walls
    double pressureTime_ = 0.0;
    double pressurePerimeterTime_ = 0.0;  // integral of perimeter dt (perimeter changes if piston moves)

    double pistonU_ = 0.0;
    double workOnGas_ = 0.0;
    long long collisions_ = 0;

    // cell list scratch space
    std::vector<int> cellHead_, cellNext_;
};

// Theory helpers ------------------------------------------------------------

// 2D Maxwell–Boltzmann speed distribution f(v) = (m v / kT) exp(-m v^2 / 2kT)
double maxwellSpeedPDF2D(double v, double kT, double m = 1.0);

// Henderson (1975) equation of state for hard disks: Z = PA/(N kT) = (1 + eta^2/8) / (1 - eta)^2
double hendersonZ(double eta);

}  // namespace thermal
