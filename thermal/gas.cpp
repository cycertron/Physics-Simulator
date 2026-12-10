// thermal/gas.cpp — implementation of the custom hard-disk gas. See gas.hpp for the physics.
#include "gas.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

namespace thermal {

static constexpr double PI = 3.14159265358979323846;

HardDiskGas::HardDiskGas(const GasParams& p, InitVelocity vinit, double fillFraction)
    : p_(p), rng_(p.seed) {
    const double r = p_.radius;
    const double usableW = (p_.Lx - 2 * r) * fillFraction;
    const double usableH = p_.Ly - 2 * r;

    // Place disks on a square lattice with spacing > 2r, then pick N random sites.
    // This guarantees no initial overlaps even at high density.
    const double spacing = 2.05 * r;
    const int nx = std::max(1, static_cast<int>(usableW / spacing));
    const int ny = std::max(1, static_cast<int>(usableH / spacing));
    if (nx * ny < p_.N)
        throw std::runtime_error("HardDiskGas: box too small for N disks at this radius");

    std::vector<int> sites(nx * ny);
    std::iota(sites.begin(), sites.end(), 0);
    std::shuffle(sites.begin(), sites.end(), rng_);

    const double dx = usableW / nx, dy = usableH / ny;
    std::uniform_real_distribution<double> jitter(-0.5, 0.5);
    const double jx = std::max(0.0, dx - 2.0 * r), jy = std::max(0.0, dy - 2.0 * r);

    parts_.resize(p_.N);
    for (int i = 0; i < p_.N; ++i) {
        const int s = sites[i];
        parts_[i].x = r + (s % nx + 0.5) * dx + jitter(rng_) * jx;
        parts_[i].y = r + (s / nx + 0.5) * dy + jitter(rng_) * jy;
    }

    // Velocities
    std::normal_distribution<double> gauss(0.0, std::sqrt(p_.kT / p_.mass));
    std::uniform_real_distribution<double> angle(0.0, 2 * PI);
    const double v0 = std::sqrt(2.0 * p_.kT / p_.mass);
    for (auto& q : parts_) {
        if (vinit == InitVelocity::Maxwell) {
            q.vx = gauss(rng_);
            q.vy = gauss(rng_);
        } else {
            const double th = angle(rng_);
            q.vx = v0 * std::cos(th);
            q.vy = v0 * std::sin(th);
        }
    }

    // Remove centre-of-mass drift, then set the exact target temperature.
    double px = 0, py = 0;
    momentum(px, py);
    for (auto& q : parts_) { q.vx -= px / (p_.N * p_.mass); q.vy -= py / (p_.N * p_.mass); }
    setTemperature(p_.kT);
}

void HardDiskGas::step(double dt) {
    // 1. Free flight
    for (auto& q : parts_) {
        q.x += q.vx * dt;
        q.y += q.vy * dt;
    }
    // 2. Walls (also moves the piston and accumulates pressure)
    handleWalls(dt);
    // 3. Disk–disk elastic collisions
    handleCollisions();
    t_ += dt;
}

void HardDiskGas::handleWalls(double dt) {
    const double r = p_.radius, m = p_.mass;

    // Move the piston (right wall).
    p_.Lx += pistonU_ * dt;

    const double xlo = r, xhi = p_.Lx - r;
    const double ylo = r, yhi = p_.Ly - r;
    for (auto& q : parts_) {
        if (q.x < xlo) {                       // left wall (fixed)
            q.x = 2 * xlo - q.x;
            wallImpulse_ += 2 * m * std::fabs(q.vx);
            q.vx = std::fabs(q.vx);
        } else if (q.x > xhi) {                // right wall (piston moving with velocity u)
            q.x = 2 * xhi - q.x;
            const double vrel = q.vx - pistonU_;   // velocity relative to the piston
            if (vrel > 0) {
                const double vnew = 2 * pistonU_ - q.vx;  // reflect in the piston frame
                wallImpulse_ += m * (q.vx - vnew);
                workOnGas_ += 0.5 * m * (vnew * vnew - q.vx * q.vx);  // energy the piston gives the gas
                q.vx = vnew;
            }
        }
        if (q.y < ylo) {
            q.y = 2 * ylo - q.y;
            wallImpulse_ += 2 * m * std::fabs(q.vy);
            q.vy = std::fabs(q.vy);
        } else if (q.y > yhi) {
            q.y = 2 * yhi - q.y;
            wallImpulse_ += 2 * m * std::fabs(q.vy);
            q.vy = -std::fabs(q.vy);
        }
    }
    // Perimeter of the region the disk centres can reach (that is where the force acts).
    pressurePerimeterTime_ += 2.0 * ((p_.Lx - 2 * r) + (p_.Ly - 2 * r)) * dt;
    pressureTime_ += dt;
}

void HardDiskGas::handleCollisions() {
    const double r = p_.radius, d = 2 * r, d2 = d * d;
    // Cell list: cells at least one diameter wide, so colliding pairs are in the same or adjacent cells.
    const int ncx = std::max(1, static_cast<int>(p_.Lx / d));
    const int ncy = std::max(1, static_cast<int>(p_.Ly / d));
    const double cw = p_.Lx / ncx, ch = p_.Ly / ncy;

    cellHead_.assign(ncx * ncy, -1);
    cellNext_.assign(parts_.size(), -1);
    auto cellOf = [&](const Particle& q, int& cx, int& cy) {
        cx = std::clamp(static_cast<int>(q.x / cw), 0, ncx - 1);
        cy = std::clamp(static_cast<int>(q.y / ch), 0, ncy - 1);
    };
    for (int i = 0; i < static_cast<int>(parts_.size()); ++i) {
        int cx, cy;
        cellOf(parts_[i], cx, cy);
        const int c = cy * ncx + cx;
        cellNext_[i] = cellHead_[c];
        cellHead_[c] = i;
    }

    // Visit each cell and its "forward" neighbours so every pair is checked once.
    static const int nb[5][2] = {{0, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
    for (int cy = 0; cy < ncy; ++cy)
        for (int cx = 0; cx < ncx; ++cx)
            for (const auto& o : nb) {
                const int ox = cx + o[0], oy = cy + o[1];
                if (ox < 0 || ox >= ncx || oy >= ncy) continue;
                const int c1 = cy * ncx + cx, c2 = oy * ncx + ox;
                for (int i = cellHead_[c1]; i != -1; i = cellNext_[i]) {
                    for (int j = (c1 == c2 ? cellNext_[i] : cellHead_[c2]); j != -1; j = cellNext_[j]) {
                        Particle& a = parts_[i];
                        Particle& b = parts_[j];
                        double rx = b.x - a.x, ry = b.y - a.y;
                        const double dist2 = rx * rx + ry * ry;
                        if (dist2 >= d2 || dist2 == 0.0) continue;
                        const double dist = std::sqrt(dist2);
                        const double nx = rx / dist, ny = ry / dist;   // unit normal a -> b
                        const double vn = (a.vx - b.vx) * nx + (a.vy - b.vy) * ny;
                        if (vn > 0) {
                            // Approaching: equal-mass elastic collision swaps the normal velocity components.
                            a.vx -= vn * nx; a.vy -= vn * ny;
                            b.vx += vn * nx; b.vy += vn * ny;
                            ++collisions_;
                        }
                        // Remove the overlap symmetrically (does not change velocities or energy).
                        const double push = 0.5 * (d - dist);
                        a.x -= push * nx; a.y -= push * ny;
                        b.x += push * nx; b.y += push * ny;
                    }
                }
            }
}

double HardDiskGas::kineticEnergy() const {
    double ke = 0;
    for (const auto& q : parts_) ke += q.vx * q.vx + q.vy * q.vy;
    return 0.5 * p_.mass * ke;
}

double HardDiskGas::temperature() const { return kineticEnergy() / p_.N; }
double HardDiskGas::area() const { return p_.Lx * p_.Ly; }
double HardDiskGas::accessibleArea() const { return (p_.Lx - 2 * p_.radius) * (p_.Ly - 2 * p_.radius); }
double HardDiskGas::packingFraction() const { return p_.N * PI * p_.radius * p_.radius / area(); }

double HardDiskGas::measuredPressure() const {
    return pressurePerimeterTime_ > 0 ? wallImpulse_ / pressurePerimeterTime_ : 0.0;
}

void HardDiskGas::resetPressure() {
    wallImpulse_ = 0;
    pressureTime_ = 0;
    pressurePerimeterTime_ = 0;
}

void HardDiskGas::momentum(double& px, double& py) const {
    px = py = 0;
    for (const auto& q : parts_) { px += p_.mass * q.vx; py += p_.mass * q.vy; }
}

void HardDiskGas::setTemperature(double kT) {
    const double cur = temperature();
    if (cur <= 0) return;
    const double s = std::sqrt(kT / cur);
    for (auto& q : parts_) { q.vx *= s; q.vy *= s; }
}

double HardDiskGas::spatialEntropy(int nx, int ny) const {
    std::vector<int> count(nx * ny, 0);
    for (const auto& q : parts_) {
        const int cx = std::clamp(static_cast<int>(q.x / p_.Lx * nx), 0, nx - 1);
        const int cy = std::clamp(static_cast<int>(q.y / p_.Ly * ny), 0, ny - 1);
        ++count[cy * nx + cx];
    }
    double S = 0;
    for (int c : count)
        if (c > 0) {
            const double pr = static_cast<double>(c) / p_.N;
            S -= pr * std::log(pr);
        }
    return S;
}

double HardDiskGas::velocityEntropy(int bins) const {
    // Histogram range: +/- 5 thermal widths of the current temperature.
    const double sigma = std::sqrt(temperature() / p_.mass);
    const double vmax = 5.0 * sigma, w = 2 * vmax / bins;
    auto H1 = [&](bool useX) {
        std::vector<int> h(bins, 0);
        for (const auto& q : parts_) {
            const double v = useX ? q.vx : q.vy;
            const int b = static_cast<int>((v + vmax) / w);
            if (b >= 0 && b < bins) ++h[b];
        }
        double H = 0;
        for (int c : h)
            if (c > 0) {
                const double g = c / (p_.N * w);  // probability density
                H -= g * std::log(g) * w;
            }
        return H;
    };
    return H1(true) + H1(false);
}

double maxwellSpeedPDF2D(double v, double kT, double m) {
    return (m * v / kT) * std::exp(-m * v * v / (2 * kT));
}

double hendersonZ(double eta) {
    return (1 + eta * eta / 8) / ((1 - eta) * (1 - eta));
}

}  // namespace thermal
