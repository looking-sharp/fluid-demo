#include "fluid_solver.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace {
double squaredLength(double x, double y, double z) {
    return x*x + y*y + z*z;
}

double clampToWall(double value, double radius, double extent) {
    return std::min(extent - radius, std::max(radius, value));
}
/**
 * @brief fast inverse square root calculation
 * @param number number to inverse sqrt
 * @return the approx inverse sqrt of that number
 */
float inverse_sqrt(float number)
{
    const float threehalfs = 1.5F;
    float x2 = number * 0.5F;
    float y = number;
    std::int32_t i; std::memcpy(&i, &y, 4); // adjusted floating floating point trick to work on mac, as longs are 8 bytes on mac and 4 bytes on windows
    i = 0x5f3759df - (i >> 1);
    std::memcpy(&y, &i, 4);
    y = y * (threehalfs - (x2 * y * y));
    return y;
}
}

FluidSolver::FluidSolver() {
    const double pi = std::acos(-1.0);
    const double h = support;
    const double poly6 = 315 / (64 * pi * std::pow(h, 9));
    const double spiky = -45 / (pi * std::pow(h, 6));

    // Normalize density against a uniform 3D lattice at the release spacing.
    double latticeDensity = 0;
    const int reach = static_cast<int>(std::ceil(h / spacing));
    for (int x = -reach; x <= reach; ++x) {
        for (int y = -reach; y <= reach; ++y) {
            for (int z = -reach; z <= reach; ++z) {
                const double r2 = (x*x + y*y + z*z) * (spacing * spacing);
                latticeDensity += poly6 * std::pow(std::max(0.0, h*h - r2), 3);
            }
        }
    }
    densityWeight = poly6 / latticeDensity;
    gradientWeight = spiky / latticeDensity;
    selfDensity = densityWeight * std::pow(h, 6);
    referenceKernel = densityWeight * std::pow(h*h * (1 - 0.3*0.3), 3);

    gridWidth = static_cast<int>(std::ceil(box.width / h)) + 2;
    const int rows = static_cast<int>(std::ceil(box.height / h)) + 2;
    const int layers = static_cast<int>(std::ceil(box.depth / h)) + 2;
    gridLayer = gridWidth * rows;
    grid.resize(gridLayer * layers);
    int offset = 0;
    for (int z = -1; z <= 1; ++z) {
        for (int y = -1; y <= 1; ++y) {
            for (int x = -1; x <= 1; ++x) {
                neighborOffsets[offset++] = x + y * gridWidth + z * gridLayer;
            }
        }
    }
    createBoundaryParticles();
    reset();
}

int FluidSolver::gridCell(double x, double y, double z) const {
    return (1 + static_cast<int>(std::floor(x / support))) +
           (1 + static_cast<int>(std::floor(y / support))) * gridWidth +
           (1 + static_cast<int>(std::floor(z / support))) * gridLayer;
}

/**
 * @brief Creates the boundry particles around the box for better collision
 */
void FluidSolver::createBoundaryParticles() {
    boundaryParticles.clear();
    const int layers = 1;   // Number of layers extending outside each wall

    // X-facing walls
    for (int k = 1; k <= layers; ++k) {
        for (double y = 0; y <= box.height; y += spacing) {
            for (double z = 0; z <= box.depth; z += spacing) {
                boundaryParticles.push_back({radius - k * spacing, y, z});
                boundaryParticles.push_back({box.width - radius + k * spacing, y, z});
            }
        }
    }

    // Y-facing walls
    for (int k = 1; k <= layers; ++k) {
        for (double x = 0; x <= box.width; x += spacing) {
            for (double z = 0; z <= box.depth; z += spacing) {
                boundaryParticles.push_back({x, radius - k * spacing, z});
                boundaryParticles.push_back({x, box.height - radius + k * spacing, z});
            }
        }
    }

    // Z-facing walls
    for (int k = 1; k <= layers; ++k) {
        for (double x = 0; x <= box.width; x += spacing) {
            for (double y = 0; y <= box.height; y += spacing) {
                boundaryParticles.push_back({x, y, radius - k * spacing});
                boundaryParticles.push_back({x, y, box.depth - radius + k * spacing});
            }
        }
    }
    boundaryGrid.resize(grid.size());
    for (std::size_t i = 0; i < boundaryParticles.size(); ++i) {
        const auto& b = boundaryParticles[i];
        boundaryGrid[gridCell(b.x, b.y, b.z)].push_back(i);
    }
}

bool FluidSolver::overlapsRelease(const FluidSource& center, const FluidSphere& sphere) const {
    const double dx = std::max(0.0, std::abs(center.x - sphere.x) - (layerRows - 1) * spacing / 2);
    const double dz = std::max(0.0, std::abs(center.z - sphere.z) - (layerCols - 1) * spacing / 2);
    const double clearance = sphere.radius + radius;
    return squaredLength(dx, center.y - sphere.y, dz) < clearance * clearance;
}

bool FluidSolver::setSourcePosition(double x, double y, double z) {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return false;
    FluidSource next{clampToWall(x, radius + (layerRows - 1) * spacing / 2, box.width),
                     clampToWall(y, radius, box.height),
                     clampToWall(z, radius + (layerCols - 1) * spacing / 2, box.depth)};
    if ((next.x == releaseCenter.x && next.y == releaseCenter.y && next.z == releaseCenter.z) ||
        overlapsRelease(next, obstacle)) return false;
    releaseCenter = next;
    reset();
    return true;
}

bool FluidSolver::setSpherePosition(double x, double y, double z) {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return false;
    // Leave one bead diameter between the sphere surface and each wall.
    const double margin = obstacle.radius + 2 * radius;
    FluidSphere next{clampToWall(x, margin, box.width), clampToWall(y, margin, box.height),
                     clampToWall(z, margin, box.depth), obstacle.radius};
    if ((next.x == obstacle.x && next.y == obstacle.y && next.z == obstacle.z) ||
        overlapsRelease(releaseCenter, next)) return false;
    obstacle = next;
    reset();
    return true;
}

bool FluidSolver::setReleaseLayers(int layers) {
    const int steps = static_cast<int>(std::lround(duration / dt));
    if (layers == releaseLayers || layers < 1 || layers > (steps + releaseInterval - 1) / releaseInterval)
        return false;
    releaseLayers = layers;
    reset();
    return true;
}

bool FluidSolver::setIterations(int count) {
    if (count < 1 || count == iterations) return false;
    iterations = count;
    reset();
    return true;
}

bool FluidSolver::setGravity(double acceleration) {
    if (!std::isfinite(acceleration) || acceleration < 0 || acceleration == gravity) return false;
    gravity = acceleration;
    reset();
    return true;
}

void FluidSolver::reset() {
    fluidParticles.clear();
    frame = contacts = errors = 0;
    time = compression = peak = 0;
    releaseLayer();
}

/**
 * @brief creates and releases a single layer of fluid particles 
 */
void FluidSolver::releaseLayer() {
    for (int i = 0; i < layerRows; ++i) {
        for (int j = 0; j < layerCols; ++j) {
            FluidParticle p;
            p.x = releaseCenter.x + (i - (layerRows - 1) / 2.0) * spacing;
            p.y = releaseCenter.y;
            p.z = releaseCenter.z + (j - (layerCols - 1) / 2.0) * spacing;
            p.vy = -1.35;
            fluidParticles.push_back(p);
        }
    }
}

/**
 * @brief corrects fluid particle position based on collisions with wall and sphere
 * @param p particle to correct positions for
 */
void FluidSolver::confine(FluidParticle& p) {
    const double dx = p.x - obstacle.x, dy = p.y - obstacle.y, dz = p.z - obstacle.z;
    const double distance = std::sqrt(squaredLength(dx, dy, dz));
    const double clearance = obstacle.radius + radius;
    if (distance < clearance) {
        const double factor = distance == 0 ? 0 : clearance / distance;
        p.x = obstacle.x + dx * factor;
        p.y = obstacle.y + (distance == 0 ? clearance : dy * factor);
        p.z = obstacle.z + dz * factor;
        p.touched = true;
    }
    p.x = clampToWall(p.x, radius, box.width);
    p.y = clampToWall(p.y, radius, box.height);
    p.z = clampToWall(p.z, radius, box.depth);
}

double FluidSolver::measureDensity() {
    const double h2 = support * support;
    for (auto& cell : grid) {
        cell.clear();
    }
    pairs.clear();
    boundaryPairs.clear();
    for (std::size_t i = 0; i < fluidParticles.size(); ++i) {
        auto& p = fluidParticles[i];
        p.density = selfDensity;
        p.gx = p.gy = p.gz = p.otherGradientSq = 0;
        p.dx = p.dy = p.dz = 0;
        const int cell = gridCell(p.x, p.y, p.z);
        // Earlier particles are already in the grid, so each pair contributes once.
        for (int offset : neighborOffsets) {
            for (std::size_t j : grid[cell + offset]) {
                auto& q = fluidParticles[j];
                const double dx = p.x - q.x, dy = p.y - q.y, dz = p.z - q.z;
                const double d2 = squaredLength(dx, dy, dz);
                if (d2 >= h2) continue;
                const double gap2 = h2 - d2;
                const double kernel = densityWeight * gap2 * gap2 * gap2;
                p.density += kernel;
                q.density += kernel;
                if (d2 < 1e-18) continue;
                const double invD = inverse_sqrt(d2);
                const double d = d2 * invD;
                const double gap = support - d;
                const double grad = gradientWeight * (gap * gap) * invD;
                const double gx = grad * dx, gy = grad * dy, gz = grad * dz;
                const double squared = squaredLength(gx, gy, gz);
                p.gx += gx;
                p.gy += gy;
                p.gz += gz;
                p.otherGradientSq += squared;
                q.gx -= gx;
                q.gy -= gy;
                q.gz -= gz;
                q.otherGradientSq += squared;
                pairs.push_back({i, j, gx, gy, gz, kernel});
            }
        }
        for (int offset : neighborOffsets) {
            for (std::size_t j : boundaryGrid[cell + offset]) {
                const auto& b = boundaryParticles[j];
                const double dx = p.x - b.x, dy = p.y - b.y, dz = p.z - b.z;
                const double d2 = squaredLength(dx, dy, dz);
                if (d2 >= h2 || d2 < 1e-18) continue;
                const double gap2 = h2 - d2;
                const double kernel = densityWeight * gap2 * gap2 * gap2;
                p.density += kernel;
                const double invD = inverse_sqrt(d2);
                const double gap = support - d2 * invD;
                const double grad = gradientWeight * (gap * gap) * invD;
                const double gx = grad * dx, gy = grad * dy, gz = grad * dz;
                p.gx += gx;
                p.gy += gy;
                p.gz += gz;
                p.otherGradientSq += squaredLength(gx, gy, gz);
                boundaryPairs.push_back({i, gx, gy, gz, kernel});
            }
        }
        grid[cell].push_back(i);
    }
    double maximum = 0;
    for (const auto& p : fluidParticles) {
        maximum = std::max(maximum, p.density - 1);
    }
    return maximum;
}

void FluidSolver::correctDensity() {
    const int count = static_cast<int>(fluidParticles.size());
    #pragma omp parallel for
    for(int i = 0; i < count; i++) {
        auto& p = fluidParticles[i];
        const double denominator = squaredLength(p.gx, p.gy, p.gz) + p.otherGradientSq;
        // Neighbors are missing at the free surface. Only constrain compression.
        p.lambda = -std::max(0.0, p.density - 1) / (denominator + 0.10);
    }
    for (const auto& pair : pairs) {
        auto& p = fluidParticles[pair.p];
        auto& q = fluidParticles[pair.q];
        const double ratio = pair.kernel / referenceKernel;
        const double square = ratio * ratio;
        const double pressure = -0.00008 * square * square;
        const double factor = p.lambda + q.lambda + pressure;
        p.dx += pair.gx * factor;
        p.dy += pair.gy * factor;
        p.dz += pair.gz * factor;
        q.dx -= pair.gx * factor;
        q.dy -= pair.gy * factor;
        q.dz -= pair.gz * factor;
    }
    // Multiple wall samples can affect one fluid particle; accumulate in order.
    for (const auto& pair : boundaryPairs) {
        auto& p = fluidParticles[pair.p];
        const double ratio = pair.kernel / referenceKernel;
        const double square = ratio * ratio;
        const double pressure = -0.00008 * square * square;
        const double factor = p.lambda + pressure;
        p.dx += pair.gx * factor;
        p.dy += pair.gy * factor;
        p.dz += pair.gz * factor;
    }
    #pragma omp parallel for 
    for (int i = 0; i < count; i++) {
        auto& p = fluidParticles[i];
        p.x += p.dx;
        p.y += p.dy;
        p.z += p.dz;
        confine(p);
    }
}

void FluidSolver::step() {
    if (frame >= std::lround(duration / dt)) return;
    if (frame > 0 && frame % releaseInterval == 0 && frame < releaseLayers * releaseInterval) {
        releaseLayer();
    }
    const int count = static_cast<int>(fluidParticles.size());
    #pragma omp parallel for
    for (int i = 0; i < count; i++) {
        auto& p = fluidParticles[i];
        p.oldX = p.x;
        p.oldY = p.y;
        p.oldZ = p.z;
        p.vy -= gravity * dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.z += p.vz * dt;
        confine(p);
    }
    for (int iteration = 0; iteration < iterations; ++iteration) {
        measureDensity();
        correctDensity();
    }
    compression = measureDensity();
    peak = std::max(peak, compression);

    #pragma omp parallel for
    for (int i = 0; i < count; i++) {
        auto& p = fluidParticles[i];
        p.vx = (p.x - p.oldX) / dt;
        p.vy = (p.y - p.oldY) / dt;
        p.vz = (p.z - p.oldZ) / dt;
    }
    // Apply XSPH from a common velocity snapshot, after all pair contributions.
    for (const auto& pair : pairs) {
        auto& p = fluidParticles[pair.p];
        auto& q = fluidParticles[pair.q];
        const double weight = 0.035 * pair.kernel;
        const double dx = weight * (q.vx - p.vx);
        const double dy = weight * (q.vy - p.vy);
        const double dz = weight * (q.vz - p.vz);
        p.dx += dx;
        p.dy += dy;
        p.dz += dz;
        q.dx -= dx;
        q.dy -= dy;
        q.dz -= dz;
    }
    const double eps = 1e-8;
    const double minimumDistance = obstacle.radius + radius - eps;
    int touched = 0, invalid = 0;
    #pragma omp parallel for reduction(+:touched,invalid)
    for (int i = 0; i < count; i++) {
        auto& p = fluidParticles[i];
        p.vx += p.dx;
        p.vy += p.dy;
        p.vz += p.dz;
        touched += p.touched;
        const bool inside = squaredLength(p.x - obstacle.x, p.y - obstacle.y, p.z - obstacle.z)
                            < minimumDistance * minimumDistance;
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) ||
            !std::isfinite(p.vx) || !std::isfinite(p.vy) || !std::isfinite(p.vz) ||
            inside || p.x < radius - eps || p.y < radius - eps || p.z < radius - eps ||
            p.x > box.width - radius + eps || p.y > box.height - radius + eps ||
            p.z > box.depth - radius + eps) {
            ++invalid;
        }
    }
    contacts = touched;
    errors += invalid;
    ++frame;
    time = frame * dt;
}
