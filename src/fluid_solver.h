#pragma once

#include <array>
#include <cstddef>
#include <vector>

struct FluidParticle {
    double x = 0, y = 0, z = 0;
    double vx = 0, vy = 0, vz = 0;
    bool touched = false;

private:
    friend class FluidSolver;
    double oldX = 0, oldY = 0, oldZ = 0;
    double density = 0, lambda = 0;
    double gx = 0, gy = 0, gz = 0, otherGradientSq = 0;
    double dx = 0, dy = 0, dz = 0;
};

struct FluidBox {
    double width, height, depth;
};

struct FluidSphere {
    double x, y, z, radius;
};

struct FluidSource {
    double x, y, z;
};

struct BoundaryParticle {
    double x, y, z;
};

class FluidSolver {
public:
    FluidSolver();
    void reset();
    void step();
    bool setSourcePosition(double x, double y, double z);
    bool setSpherePosition(double x, double y, double z);
    bool setReleaseLayers(int layers);
    bool setIterations(int count);
    bool setGravity(double acceleration);
    const FluidSource& source() const { return releaseCenter; }
    const FluidSphere& sphere() const { return obstacle; }

    const FluidBox box{2.50, 2.30, 1.75};
    const double radius = 0.045;
    const double dt = 1.0 / 75.0;
    const double duration = 4.0;

    double time = 0;
    std::vector<FluidParticle> fluidParticles;
    std::vector<BoundaryParticle> boundaryParticles;

    int contactCount() const { return contacts; }
    int boundaryErrors() const { return errors; }
    double maxCompression() const { return compression; }
    double peakCompression() const { return peak; }

private:
    struct Pair {
        std::size_t p, q;
        double gx, gy, gz, kernel;
    };
    struct BoundaryPair {
        std::size_t p;
        double gx, gy, gz, kernel;
    };

    void createBoundaryParticles();
    void releaseLayer();
    bool overlapsRelease(const FluidSource& center, const FluidSphere& sphere) const;
    int gridCell(double x, double y, double z) const;
    void confine(FluidParticle& p);
    double measureDensity();
    void correctDensity();

    const double spacing = 0.108;
    const double support = 1.9 * spacing;
    static constexpr int layerRows = 6, layerCols = 6, releaseInterval = 5;
    FluidSource releaseCenter{box.width / 2, 2.17, box.depth / 2};
    FluidSphere obstacle{1.22, 0.74, 0.86, 0.37};
    int releaseLayers = 16, iterations = 3;
    double gravity = 9.81;
    double densityWeight, gradientWeight, selfDensity, referenceKernel;
    int gridWidth, gridLayer;
    std::array<int, 27> neighborOffsets;
    std::vector<std::vector<std::size_t>> grid;
    std::vector<std::vector<std::size_t>> boundaryGrid;
    std::vector<Pair> pairs;
    std::vector<BoundaryPair> boundaryPairs;
    int frame = 0, contacts = 0, errors = 0;
    double compression = 0, peak = 0;
};
