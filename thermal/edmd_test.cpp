// thermal/edmd_test.cpp — self-checks for the event-driven engine. Exit code 0 = all passed.
//   build: see CMakeLists.txt (target edmd_test, also run by `ctest`)
#include "edmd.hpp"

#include <cmath>
#include <cstdio>

using namespace thermal;
static constexpr double PI = 3.14159265358979323846;
static int failures = 0;

static void check(bool ok, const char* what, double value) {
    std::printf("  [%s] %-46s %.3e\n", ok ? "PASS" : "FAIL", what, value);
    if (!ok) ++failures;
}

int main() {
    std::puts("Periodic box, eta = 0.40, N = 300");
    {
        GasParams p; p.N = 300; p.Lx = p.Ly = std::sqrt(p.N * PI / 0.40); p.seed = 5;
        EventDrivenGas g(p, Boundary::Periodic);
        const double E0 = g.kineticEnergy();
        double px0, py0; g.momentum(px0, py0);
        g.advanceTo(100);
        double px, py; g.momentum(px, py);
        check(g.collisionCount() > 10000, "collisions happen", static_cast<double>(g.collisionCount()));
        check(std::fabs(g.kineticEnergy() / E0 - 1) < 1e-12, "energy conserved (relative error)", std::fabs(g.kineticEnergy() / E0 - 1));
        check(std::hypot(px - px0, py - py0) < 1e-10, "momentum conserved", std::hypot(px - px0, py - py0));
        check(g.minGap() > -1e-9, "disks never overlap (min gap)", g.minGap());
    }

    std::puts("Hard walls, eta = 0.30, N = 300");
    {
        GasParams p; p.N = 300; p.Lx = p.Ly = std::sqrt(p.N * PI / 0.30) + 2; p.seed = 6;
        EventDrivenGas g(p, Boundary::Walls);
        const double E0 = g.kineticEnergy();
        g.advanceTo(100);
        bool inside = true;
        for (const auto& q : g.particles())
            inside = inside && q.x > p.radius - 1e-9 && q.x < p.Lx - p.radius + 1e-9 && q.y > p.radius - 1e-9 && q.y < p.Ly - p.radius + 1e-9;
        check(std::fabs(g.kineticEnergy() / E0 - 1) < 1e-12, "energy conserved (relative error)", std::fabs(g.kineticEnergy() / E0 - 1));
        check(g.minGap() > -1e-9, "disks never overlap (min gap)", g.minGap());
        check(inside, "every disk stays inside the walls", inside);
    }

    std::puts("Physics: dilute periodic gas obeys the hard-disk EOS");
    {
        GasParams p; p.N = 400; p.Lx = p.Ly = std::sqrt(p.N * PI / 0.05); p.seed = 7;
        EventDrivenGas g(p, Boundary::Periodic);
        g.advanceTo(50);
        g.resetMeasurements();
        g.advanceTo(2050);
        const double Z = g.compressibility(), Zh = hendersonZ(g.packingFraction());
        check(std::fabs(Z / Zh - 1) < 0.01, "Z within 1% of Henderson at eta = 0.05", Z / Zh - 1);
    }

    std::printf(failures ? "%d check(s) FAILED\n" : "All checks passed\n", failures);
    return failures ? 1 : 0;
}
