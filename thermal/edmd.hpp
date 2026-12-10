#pragma once
/*
 * thermal/edmd.hpp — Event-driven molecular dynamics (EDMD) for hard disks.
 *
 * The time-stepped engine in gas.hpp finds collisions only after disks overlap, then pushes
 * them apart. That is fast and simple, but it biases the pressure at high density.
 * This engine has no time step. Between collisions every disk moves in a straight line,
 * so the exact time at which two disks touch can be solved for:
 *
 *     | dr + dv t | = 2r   ->   t = ( -b - sqrt(b^2 - dv^2 (dr^2 - 4r^2)) ) / dv^2,   b = dr . dv
 *
 * The simulation jumps from one collision to the next (Alder & Wainwright 1959). Disks never
 * overlap, and energy and momentum are conserved to round-off.
 *
 * Two boundary types:
 *   Walls     hard walls, the same box as HardDiskGas; pressure from wall impulse.
 *   Periodic  no walls at all (a disk leaving one side re-enters the other), so there is no
 *             wall layering and the gas is a sample of the bulk. Pressure comes from the
 *             collision virial (Clausius / Erpenbeck & Wood 1977):
 *
 *               P A = KE + (1 / 2t) * sum over collisions of  2r * |dv_n|        (2D, m = 1)
 *
 * Cost: O(N) per collision (each disk's next event is found by scanning all others).
 * shortcut: no cell list, so it is slow above a few thousand disks; add cell-crossing events to scale up.
 */

#include "gas.hpp"

#include <vector>

namespace thermal {

enum class Boundary { Walls, Periodic };

class EventDrivenGas {
public:
    // Initial state uses the same placement and velocity set-up as HardDiskGas.
    EventDrivenGas(const GasParams& p, Boundary b, InitVelocity vinit = InitVelocity::Maxwell);

    // Process every collision up to time t, then move all disks to time t.
    void advanceTo(double t);

    double time() const { return t_; }
    double kineticEnergy() const;
    double temperature() const { return kineticEnergy() / p_.N; }   // kT = KE / N, as in HardDiskGas
    void momentum(double& px, double& py) const;

    // Pressure-area area: full box for Periodic, area reachable by disk centres for Walls
    // (matching the convention of experiments E2–E6).
    double area() const;
    double packingFraction() const;            // N pi r^2 / area()

    // Compressibility Z = PA / NkT measured since the last resetMeasurements().
    double compressibility() const;
    void resetMeasurements();

    long long collisionCount() const { return collisions_; }
    double minGap() const;                     // min over pairs of (distance - 2r); must never go negative. O(N^2), for tests.
    const std::vector<Particle>& particles() const { return parts_; }

private:
    enum : int { XWALL = -1, YWALL = -2, REPREDICT = -3, NONE = -4 };
    struct Event { double t; int partner; long long partnerCount; };

    void drift(double t);                      // move every disk to time t
    void predict(int i);                       // find disk i's next event
    void delta(int i, int j, double& dx, double& dy) const;   // r_j - r_i (minimum image if periodic)
    void repredictAfterChange(int a, int b);   // a, b, and every disk whose next event involved them

    GasParams p_;
    Boundary bc_;
    std::vector<Particle> parts_;
    std::vector<Event> ev_;
    std::vector<long long> count_;             // velocity changes per disk (to detect stale events)
    std::vector<double> deadline_;             // Periodic: re-predict before a disk travels far enough to meet a new image
    double reach_ = 0;                         // that travel distance
    double t_ = 0, t0_ = 0;
    double virial_ = 0, wallImpulse_ = 0;
    long long collisions_ = 0;
};

}  // namespace thermal
