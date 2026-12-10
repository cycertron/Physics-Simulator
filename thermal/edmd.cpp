// thermal/edmd.cpp — event-driven hard-disk gas. See edmd.hpp for the physics.
#include "edmd.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace thermal {

static constexpr double PI = 3.14159265358979323846;
static constexpr double INF = std::numeric_limits<double>::infinity();

EventDrivenGas::EventDrivenGas(const GasParams& p, Boundary b, InitVelocity vinit) : p_(p), bc_(b) {
    parts_ = HardDiskGas(p, vinit).particles();   // same overlap-free start as the time-stepped engine
    const int n = p_.N;
    ev_.assign(n, Event{INF, NONE, 0});
    count_.assign(n, 0);
    deadline_.assign(n, INF);
    if (bc_ == Boundary::Periodic) {
        // Two disks that each move less than reach_ can only meet through the image that is
        // nearest now, so the minimum-image convention stays exact between re-predictions.
        reach_ = 0.5 * (0.5 * std::min(p_.Lx, p_.Ly) - 2 * p_.radius);
        if (reach_ <= 0) throw std::runtime_error("EventDrivenGas: periodic box must be wider than 4 radii");
        for (int i = 0; i < n; ++i) {
            const double v = std::hypot(parts_[i].vx, parts_[i].vy);
            deadline_[i] = v > 0 ? reach_ / v : INF;
        }
    }
    for (int i = 0; i < n; ++i) predict(i);
}

void EventDrivenGas::delta(int i, int j, double& dx, double& dy) const {
    dx = parts_[j].x - parts_[i].x;
    dy = parts_[j].y - parts_[i].y;
    if (bc_ == Boundary::Periodic) {
        dx -= p_.Lx * std::round(dx / p_.Lx);
        dy -= p_.Ly * std::round(dy / p_.Ly);
    }
}

void EventDrivenGas::drift(double t) {
    const double dt = t - t_;
    for (auto& q : parts_) {
        q.x += q.vx * dt;
        q.y += q.vy * dt;
        if (bc_ == Boundary::Periodic) {
            q.x -= p_.Lx * std::floor(q.x / p_.Lx);
            q.y -= p_.Ly * std::floor(q.y / p_.Ly);
        }
    }
    t_ = t;
}

void EventDrivenGas::predict(int i) {
    const Particle& a = parts_[i];
    const double r = p_.radius, s2 = 4 * r * r;
    Event best{INF, NONE, 0};

    if (bc_ == Boundary::Walls) {
        auto wall = [&](double x, double v, double hi, int kind) {
            if (v == 0) return;
            const double tw = t_ + std::max(0.0, ((v > 0 ? hi - r : r) - x) / v);
            if (tw < best.t) best = {tw, kind, 0};
        };
        wall(a.x, a.vx, p_.Lx, XWALL);
        wall(a.y, a.vy, p_.Ly, YWALL);
    } else {
        const double v = std::hypot(a.vx, a.vy);
        deadline_[i] = v > 0 ? t_ + reach_ / v : INF;
        best = {deadline_[i], REPREDICT, 0};
    }

    for (int j = 0; j < p_.N; ++j) {
        if (j == i) continue;
        double dx, dy;
        delta(i, j, dx, dy);
        const double dvx = parts_[j].vx - a.vx, dvy = parts_[j].vy - a.vy;
        const double b = dx * dvx + dy * dvy;
        if (b >= 0) continue;                                  // moving apart
        const double dv2 = dvx * dvx + dvy * dvy, c = dx * dx + dy * dy - s2;
        const double disc = b * b - dv2 * c;
        if (disc < 0) continue;                                // they miss
        const double tc = t_ + std::max(0.0, c / (-b + std::sqrt(disc)));   // smaller root, cancellation-free
        if (bc_ == Boundary::Periodic && tc > std::min(deadline_[i], deadline_[j])) continue;
        if (tc < best.t) best = {tc, j, count_[j]};
    }
    ev_[i] = best;
}

void EventDrivenGas::repredictAfterChange(int a, int b) {
    predict(a);
    if (b >= 0) predict(b);
    for (int k = 0; k < p_.N; ++k)
        if (k != a && k != b && (ev_[k].partner == a || (b >= 0 && ev_[k].partner == b))) predict(k);
}

void EventDrivenGas::advanceTo(double tEnd) {
    for (;;) {
        int i = 0;
        for (int k = 1; k < p_.N; ++k) if (ev_[k].t < ev_[i].t) i = k;
        const Event e = ev_[i];
        if (e.t > tEnd) break;
        drift(e.t);
        Particle& a = parts_[i];

        if (e.partner >= 0) {
            const int j = e.partner;
            if (count_[j] != e.partnerCount) { predict(i); continue; }   // partner changed course since
            Particle& b = parts_[j];
            double nx, ny;
            delta(i, j, nx, ny);
            const double d = std::hypot(nx, ny);
            nx /= d; ny /= d;
            const double vn = (a.vx - b.vx) * nx + (a.vy - b.vy) * ny;   // approach speed, > 0
            a.vx -= vn * nx; a.vy -= vn * ny;                            // equal masses: swap normal components
            b.vx += vn * nx; b.vy += vn * ny;
            virial_ += 2 * p_.radius * vn * p_.mass;                     // r_ij . dp_i  at contact
            ++count_[i]; ++count_[j]; ++collisions_;
            // Velocities changed, so restart both travel windows before anyone uses them.
            if (bc_ == Boundary::Periodic)
                for (int k : {i, j}) deadline_[k] = t_ + reach_ / std::hypot(parts_[k].vx, parts_[k].vy);
            repredictAfterChange(i, j);
        } else if (e.partner == XWALL || e.partner == YWALL) {
            double& v = e.partner == XWALL ? a.vx : a.vy;
            wallImpulse_ += 2 * p_.mass * std::fabs(v);
            v = -v;
            ++count_[i];
            repredictAfterChange(i, -1);
        } else {
            predict(i);                                                  // travel window used up
        }
    }
    drift(tEnd);
}

double EventDrivenGas::kineticEnergy() const {
    double ke = 0;
    for (const auto& q : parts_) ke += q.vx * q.vx + q.vy * q.vy;
    return 0.5 * p_.mass * ke;
}

void EventDrivenGas::momentum(double& px, double& py) const {
    px = py = 0;
    for (const auto& q : parts_) { px += p_.mass * q.vx; py += p_.mass * q.vy; }
}

double EventDrivenGas::area() const {
    const double r = p_.radius;
    return bc_ == Boundary::Periodic ? p_.Lx * p_.Ly : (p_.Lx - 2 * r) * (p_.Ly - 2 * r);
}

double EventDrivenGas::packingFraction() const { return p_.N * PI * p_.radius * p_.radius / area(); }

double EventDrivenGas::compressibility() const {
    const double dt = t_ - t0_, ke = kineticEnergy();          // N kT = KE in 2D
    if (dt <= 0 || ke <= 0) return 0;
    if (bc_ == Boundary::Periodic) return 1 + virial_ / (2 * ke * dt);
    const double r = p_.radius, perimeter = 2 * ((p_.Lx - 2 * r) + (p_.Ly - 2 * r));
    return wallImpulse_ / (perimeter * dt) * area() / ke;
}

void EventDrivenGas::resetMeasurements() {
    t0_ = t_;
    virial_ = wallImpulse_ = 0;
}

double EventDrivenGas::minGap() const {
    double g = INF;
    for (int i = 0; i < p_.N; ++i)
        for (int j = i + 1; j < p_.N; ++j) {
            double dx, dy;
            delta(i, j, dx, dy);
            g = std::min(g, std::hypot(dx, dy) - 2 * p_.radius);
        }
    return g;
}

}  // namespace thermal
