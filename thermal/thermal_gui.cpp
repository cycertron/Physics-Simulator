/*
 * thermal/thermal_gui.cpp — "Thermal Lab": interactive front end for the custom hard-disk gas.
 *
 * Uses SFML for drawing and ImGui for controls, but every bit of physics comes from
 * thermal/gas.cpp (no Box2D). Lets you change N, disk size, temperature and box size live,
 * push a piston, start a free expansion, and watch the measured pressure, the speed
 * histogram and the entropy compared with theory in real time.
 *
 * Controls: all in the right-hand panel. Space = pause.
 */
#include <SFML/Graphics.hpp>
#include <imgui.h>
#include <imgui-SFML.h>

#include <cmath>
#include <cstdio>
#include <deque>
#include <memory>
#include <vector>

#include "gas.hpp"

using namespace thermal;

namespace {
constexpr float PANEL_W = 470.f;

struct LabState {
    int N = 600;
    float radius = 1.0f;
    float boxW = 260.f, boxH = 180.f;
    float kT = 1.0f;
    int init = 0;              // 0 Maxwell, 1 uniform speed, 2 left half (free expansion)
    float dt = 0.02f;
    int stepsPerFrame = 4;
    float pistonSpeed = 0.f;
    bool paused = false;
    bool logging = false;
};

ImU32 speedColor(double v, double vref) {
    // blue (slow) -> orange (fast), clamped
    const float t = static_cast<float>(std::min(1.0, v / (2.2 * vref)));
    const int r = static_cast<int>(37 + t * (244 - 37));
    const int g = static_cast<int>(125 + t * (114 - 125));
    const int b = static_cast<int>(224 + t * (48 - 224));
    return IM_COL32(r, g, b, 255);
}
}  // namespace

int main() {
    sf::RenderWindow window(sf::VideoMode(1500, 900), "Thermal Lab - hard-disk ideal gas");
    window.setFramerateLimit(60);
    if (!ImGui::SFML::Init(window)) return 1;

    LabState st;
    std::unique_ptr<HardDiskGas> gas;
    std::deque<float> pHist, pIdealHist, pHendHist, tHist, sHist;
    std::vector<double> speedSamples;
    FILE* logFile = nullptr;
    double pressureWindow = 0;   // time since last pressure reset
    float lastP = 0;
    double pSum = 0; int pCount = 0;   // running average since the last change of state
    auto resetAverage = [&]() { pSum = 0; pCount = 0; };

    auto rebuild = [&]() {
        GasParams p;
        p.N = st.N; p.radius = st.radius; p.Lx = st.boxW; p.Ly = st.boxH; p.kT = st.kT;
        p.seed = static_cast<unsigned>(std::rand());
        try {
            gas = std::make_unique<HardDiskGas>(p, st.init == 1 ? InitVelocity::UniformSpeed : InitVelocity::Maxwell,
                                                st.init == 2 ? 0.5 : 1.0);
        } catch (const std::exception&) {
            st.N = std::max(10, st.N / 2);   // too dense for the box: back off
            p.N = st.N;
            gas = std::make_unique<HardDiskGas>(p);
        }
        st.pistonSpeed = 0;
        pHist.clear(); pIdealHist.clear(); pHendHist.clear(); tHist.clear(); sHist.clear();
        speedSamples.clear();
        pressureWindow = 0; lastP = 0;
        resetAverage();
    };
    rebuild();

    sf::CircleShape disk(1.f, 14);
    sf::Clock clock;
    while (window.isOpen()) {
        sf::Event ev;
        while (window.pollEvent(ev)) {
            ImGui::SFML::ProcessEvent(window, ev);
            if (ev.type == sf::Event::Closed) window.close();
            if (ev.type == sf::Event::KeyPressed && ev.key.code == sf::Keyboard::Space) st.paused = !st.paused;
            if (ev.type == sf::Event::Resized)
                window.setView(sf::View(sf::FloatRect(0, 0, static_cast<float>(ev.size.width), static_cast<float>(ev.size.height))));
        }
        ImGui::SFML::Update(window, clock.restart());

        // ---------------- physics ----------------
        if (!st.paused) {
            gas->setPistonVelocity(st.pistonSpeed);
            for (int s = 0; s < st.stepsPerFrame; ++s) {
                gas->step(st.dt);
                // stop the piston at sensible limits
                // (close packing of disks is 0.907; past ~0.8 the overlap fix-up breaks and T blows up)
                if (gas->width() < 30 * st.radius + 2 * st.radius * std::sqrt(st.N) || gas->width() > 600 ||
                    (gas->pistonVelocity() < 0 && gas->packingFraction() > 0.8)) {
                    st.pistonSpeed = 0; gas->setPistonVelocity(0);
                }
            }
            pressureWindow += st.dt * st.stepsPerFrame;
            if (pressureWindow >= 5.0) {   // average pressure over 5 time units
                lastP = static_cast<float>(gas->measuredPressure());
                gas->resetPressure();
                pressureWindow = 0;
                if (gas->pistonVelocity() == 0) { pSum += lastP; ++pCount; } else resetAverage();
                const double A = gas->accessibleArea(), T = gas->temperature();
                const double eta = st.N * 3.14159265 * st.radius * st.radius / A;
                pHist.push_back(lastP);
                pIdealHist.push_back(static_cast<float>(st.N * T / A));
                pHendHist.push_back(static_cast<float>(hendersonZ(eta) * st.N * T / A));
                tHist.push_back(static_cast<float>(T));
                sHist.push_back(static_cast<float>(gas->spatialEntropy(8, 4)));
                for (auto* d : {&pHist, &pIdealHist, &pHendHist, &tHist, &sHist})
                    if (d->size() > 200) d->pop_front();
                if (logFile)
                    std::fprintf(logFile, "%.3f,%.4f,%.6f,%.8f,%.8f,%.6f\n", gas->time(), A, T, lastP,
                                 st.N * T / A, gas->spatialEntropy(8, 4));
            }
            for (const auto& q : gas->particles()) speedSamples.push_back(std::hypot(q.vx, q.vy));
            if (speedSamples.size() > 40000) speedSamples.erase(speedSamples.begin(), speedSamples.begin() + st.N);
        }

        // ---------------- UI panel ----------------
        const sf::Vector2u ws = window.getSize();
        ImGui::SetNextWindowPos(ImVec2(ws.x - PANEL_W, 0));
        ImGui::SetNextWindowSize(ImVec2(PANEL_W, static_cast<float>(ws.y)));
        ImGui::Begin("Thermal Lab", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);

        ImGui::TextWrapped("2D hard-disk gas, custom engine. Units: r = m = k_B = 1.");
        ImGui::SeparatorText("Set-up (press Reset to apply)");
        ImGui::SliderInt("Particles N", &st.N, 20, 2000);
        ImGui::SliderFloat("Disk radius r", &st.radius, 0.5f, 3.0f, "%.2f");
        ImGui::SliderFloat("Box width", &st.boxW, 80.f, 500.f, "%.0f");
        ImGui::SliderFloat("Box height", &st.boxH, 80.f, 300.f, "%.0f");
        ImGui::SliderFloat("Initial kT", &st.kT, 0.1f, 5.f, "%.2f");
        ImGui::RadioButton("Maxwell velocities", &st.init, 0); ImGui::SameLine();
        ImGui::RadioButton("All same speed", &st.init, 1);
        ImGui::RadioButton("Free expansion (gas in left half)", &st.init, 2);
        if (ImGui::Button("Reset", ImVec2(120, 0))) rebuild();
        ImGui::SameLine();
        if (ImGui::Button(st.paused ? "Play" : "Pause", ImVec2(120, 0))) st.paused = !st.paused;

        ImGui::SeparatorText("Run-time controls");
        ImGui::SliderFloat("Time step dt", &st.dt, 0.002f, 0.08f, "%.3f");
        ImGui::SliderInt("Steps / frame", &st.stepsPerFrame, 1, 30);
        if (ImGui::Button("Heat x1.2")) { gas->setTemperature(gas->temperature() * 1.2); resetAverage(); }
        ImGui::SameLine();
        if (ImGui::Button("Cool x0.8")) { gas->setTemperature(gas->temperature() * 0.8); resetAverage(); }
        ImGui::SliderFloat("Piston speed", &st.pistonSpeed, -1.0f, 1.0f, "%.2f");
        ImGui::SameLine();
        if (ImGui::SmallButton("stop")) st.pistonSpeed = 0;

        ImGui::SeparatorText("Measurements");
        const double A = gas->accessibleArea(), T = gas->temperature();
        const double eta = st.N * 3.14159265 * st.radius * st.radius / A;
        ImGui::Text("t = %.1f    collisions = %lld", gas->time(), gas->collisionCount());
        ImGui::Text("kT = %.4f    eta = %.4f    A = %.0f", T, eta, A);
        const double pAvg = pCount ? pSum / pCount : lastP;
        ImGui::Text("P measured (last 5 t)  = %.6f", lastP);
        ImGui::Text("P measured (avg of %d) = %.6f", pCount, pAvg);
        ImGui::Text("P ideal (NkT/A) = %.6f", st.N * T / A);
        ImGui::Text("P hard-disk EOS = %.6f", hendersonZ(eta) * st.N * T / A);
        ImGui::Text("Z = PA/NkT = %.3f   (Henderson %.3f, ideal 1)", pAvg * A / (st.N * T), hendersonZ(eta));
        ImGui::Text("Work done on gas by piston = %.2f", gas->workOnGas());

        auto plotDeque = [](const char* label, const std::deque<float>& d, float h, float lo = FLT_MAX, float hi = FLT_MAX) {
            std::vector<float> v(d.begin(), d.end());
            ImGui::PlotLines(label, v.empty() ? nullptr : v.data(), static_cast<int>(v.size()), 0, nullptr,
                             lo, hi, ImVec2(PANEL_W - 140, h));
        };
        float plo = 1e30f, phi = 0;   // shared scale so the two pressure traces can be compared
        for (const auto* d : {&pHist, &pIdealHist})
            for (float x : *d) { plo = std::min(plo, x); phi = std::max(phi, x); }
        if (phi <= 0) { plo = 0; phi = 1; }
        plo *= 0.9f; phi *= 1.1f;
        plotDeque("P measured", pHist, 50, plo, phi);
        plotDeque("P ideal", pIdealHist, 50, plo, phi);
        plotDeque("kT", tHist, 40);
        plotDeque("S/Nk spatial", sHist, 40);

        // Speed histogram with the 2D Maxwell–Boltzmann curve on top
        ImGui::SeparatorText("Speed distribution  (bars = sim, line = Maxwell-Boltzmann)");
        {
            const ImVec2 p0 = ImGui::GetCursorScreenPos();
            const float W = PANEL_W - 30, H = 150;
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(p0, ImVec2(p0.x + W, p0.y + H), IM_COL32(25, 27, 31, 255));
            const int bins = 40;
            const double vmax = 4.0 * std::sqrt(T), bw = vmax / bins;
            std::vector<double> h(bins, 0);
            for (double v : speedSamples) { int b = static_cast<int>(v / bw); if (b < bins) h[b] += 1; }
            const double norm = speedSamples.empty() ? 1 : speedSamples.size() * bw;
            const double ymax = 1.3 * maxwellSpeedPDF2D(std::sqrt(T), T);
            for (int b = 0; b < bins; ++b) {
                const float x0 = p0.x + b * W / bins, x1 = x0 + W / bins - 1;
                const float y = static_cast<float>(std::min(1.0, h[b] / norm / ymax));
                dl->AddRectFilled(ImVec2(x0, p0.y + H * (1 - y)), ImVec2(x1, p0.y + H), IM_COL32(37, 125, 224, 200));
            }
            ImVec2 prev;
            for (int i = 0; i <= 100; ++i) {
                const double v = vmax * i / 100.0;
                ImVec2 pt(p0.x + static_cast<float>(W * i / 100.0),
                          p0.y + H * (1 - static_cast<float>(maxwellSpeedPDF2D(v, T) / ymax)));
                if (i) dl->AddLine(prev, pt, IM_COL32(244, 114, 48, 255), 2.f);
                prev = pt;
            }
            ImGui::Dummy(ImVec2(W, H));
            ImGui::Text("0  ...  speed  ...  %.2f", vmax);
        }

        ImGui::SeparatorText("Data");
        if (!logFile) {
            if (ImGui::Button("Start logging to thermal_log.csv")) {
                logFile = std::fopen("thermal_log.csv", "w");
                if (logFile) std::fprintf(logFile, "t,A,kT,P_measured,P_ideal,S_spatial\n");
            }
        } else if (ImGui::Button("Stop logging")) {
            std::fclose(logFile); logFile = nullptr;
        }
        ImGui::End();

        // ---------------- draw the gas ----------------
        window.clear(sf::Color(14, 16, 19));
        const float availW = ws.x - PANEL_W - 40, availH = ws.y - 40.f;
        // scale to the set-up box with head-room so an expanding piston stays on screen
        const float viewW = std::max(st.boxW * 1.25f, static_cast<float>(gas->width()));
        const float scale = std::min(availW / viewW, availH / static_cast<float>(gas->height()));
        const sf::Vector2f origin(20.f, 20.f);
        sf::RectangleShape box(sf::Vector2f(static_cast<float>(gas->width()) * scale, static_cast<float>(gas->height()) * scale));
        box.setPosition(origin);
        box.setFillColor(sf::Color(22, 25, 30));
        box.setOutlineColor(sf::Color(120, 125, 135));
        box.setOutlineThickness(2.f);
        window.draw(box);
        sf::RectangleShape piston(sf::Vector2f(6.f, static_cast<float>(gas->height()) * scale));
        piston.setPosition(origin.x + static_cast<float>(gas->width()) * scale, origin.y);
        piston.setFillColor(st.pistonSpeed != 0 ? sf::Color(242, 166, 0) : sf::Color(120, 125, 135));
        window.draw(piston);

        const double vref = std::sqrt(2 * T);
        const float rpx = std::max(1.5f, st.radius * scale);
        disk.setRadius(rpx);
        disk.setOrigin(rpx, rpx);
        for (const auto& q : gas->particles()) {
            const ImU32 c = speedColor(std::hypot(q.vx, q.vy), vref);
            disk.setFillColor(sf::Color(c & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF));
            disk.setPosition(origin.x + static_cast<float>(q.x) * scale, origin.y + static_cast<float>(q.y) * scale);
            window.draw(disk);
        }
        ImGui::SFML::Render(window);
        window.display();
    }
    if (logFile) std::fclose(logFile);
    ImGui::SFML::Shutdown();
    return 0;
}
