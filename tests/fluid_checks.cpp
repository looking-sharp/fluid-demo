#include "fluid_solver.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

bool insideWall(double coordinate, double extent, double radius) {
    const double tolerance = 1e-8;
    return coordinate >= radius - tolerance && coordinate <= extent - radius + tolerance;
}

void checkDrop(FluidSolver& sim, int layers, const char* label) {
    const auto sphere = sim.sphere();
    const int steps = static_cast<int>(std::lround(sim.duration / sim.dt));
    for (int i = 0; i < steps; ++i) {
        sim.step();
        const std::size_t expected = 36u * std::min(layers, 1 + i / 5);
        require(sim.fluidParticles.size() == expected, "incorrect number of released particles");
        int touched = 0;
        for (const auto& p : sim.fluidParticles) {
            require(std::isfinite(p.vx) && std::isfinite(p.vy) && std::isfinite(p.vz), "invalid velocity");
            require(insideWall(p.x, sim.box.width, sim.radius) &&
                    insideWall(p.y, sim.box.height, sim.radius) &&
                    insideWall(p.z, sim.box.depth, sim.radius), "particle outside box");
            const double x = p.x - sphere.x, y = p.y - sphere.y, z = p.z - sphere.z;
            require(std::sqrt(x*x + y*y + z*z) >= sphere.radius + sim.radius - 1e-8,
                    "particle inside sphere");
            if (p.touched) ++touched;
        }
        require(touched == sim.contactCount() && sim.boundaryErrors() == 0, "incorrect collision metrics");
    }
    require(std::abs(sim.time - sim.duration) < 1e-10, "run ended at the wrong time");
    const int finalContacts = sim.contactCount();
    sim.step();
    require(std::abs(sim.time - sim.duration) < 1e-10 && sim.contactCount() == finalContacts,
            "solver advanced past the end");
    std::cout << label << ": " << sim.fluidParticles.size() << " particles, "
              << finalContacts << " touched, peak excess " << 100.0 * sim.peakCompression() << "%\n";
}
}

int main() {
    try {
        FluidSolver sim;
        checkDrop(sim, 16, "default");
        const double baselinePeak = sim.peakCompression();
        const int baselineContacts = sim.contactCount();
        require(baselineContacts > 0, "default stream missed the sphere");

        sim.reset();
        require(sim.time == 0 && sim.contactCount() == 0 && sim.fluidParticles.size() == 36, "reset failed");
        checkDrop(sim, 16, "repeat");
        require(baselineContacts == sim.contactCount() && std::abs(baselinePeak - sim.peakCompression()) < 1e-10,
                "repeated drop changed");

        require(sim.setIterations(1), "could not select one density correction");
        checkDrop(sim, 16, "one correction");
        require(sim.peakCompression() > baselinePeak, "density comparison changed");

        require(sim.setIterations(3), "could not restore three corrections");
        require(sim.setSourcePosition(0.55, 2.17, 0.875), "could not place the source");
        checkDrop(sim, 16, "offset source");
        require(sim.contactCount() < baselineContacts, "offset source failed to separate from default");

        require(sim.setSourcePosition(1.25, 2.17, 0.875), "could not restore the source");
        require(sim.setSpherePosition(1.80, 0.90, 1.12), "could not place the sphere");
        require(!sim.setSpherePosition(std::numeric_limits<double>::quiet_NaN(), 0.74, 0.875),
                "accepted invalid sphere coordinates");
        checkDrop(sim, 16, "offset sphere");
        require(sim.contactCount() < baselineContacts, "offset sphere failed to separate from default");

        FluidSolver large;
        require(large.setReleaseLayers(32), "could not increase particle count");
        checkDrop(large, 32, "32 layers");

        FluidSolver gravity;
        require(gravity.setGravity(3.27), "could not lower gravity");
        checkDrop(gravity, 16, "one-third gravity");
        require(gravity.setGravity(0.0), "could not turn off gravity");
        checkDrop(gravity, 16, "zero gravity");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
