#define GL_SILENCE_DEPRECATION
#define NOMINMAX
#include <GLFW/glfw3.h>

#include "fluid_solver.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <vector>

namespace {
constexpr double pi = 3.14159265358979323846;
enum class Placement { none, source, sphere };
const double playbackSpeeds[] = {0.25, 0.5, 1.0, 1.5, 2.0};
const double sliderMargin = 24, sliderBottom = 28, sliderHeight = 6; //dims of the replay slider

struct DisplayPoint { float x, y, z; };

struct Frame {
    double time, compression;
    int contacts, errors;
    std::vector<DisplayPoint> particles;
};

struct Demo {
    FluidSolver sim;
    std::vector<Frame> recording;
    std::size_t frameIndex = 0;
    Placement placement = Placement::none;
    double yaw = 0.51, pitch = 0.24;
    double mouseX = 0, mouseY = 0;
    double previousTick = 0, elapsed = 0, nextTitleUpdate = 0;
    bool running = true, replaying = false, dragging = false, scrubbing = false;
    bool showBoundary = false, moveBlocked = false;
    int speedIndex = 2;
    bool enableSlider = true;

    Demo() { recordFrame(); }

    void recordFrame() {
        recording.push_back({sim.time, sim.maxCompression(), sim.contactCount(), sim.boundaryErrors(), {}});
        auto& points = recording.back().particles;
        points.reserve(sim.fluidParticles.size());
        for (const auto& p : sim.fluidParticles)
            points.push_back({static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)});
        frameIndex = recording.size() - 1;
    }

    void newRecording(bool startImmediately) {
        recording.clear();
        recordFrame();
        running = startImmediately;
        replaying = false;
        elapsed = 0;
    }

    void startReplay() {
        frameIndex = 0;
        elapsed = 0;
        replaying = running = true;
    }

    void seekFrame(long index){
        index = std::max(0L, std::min(index, static_cast<long>(recording.size()) - 1));
        frameIndex = static_cast<std::size_t>(index);
        elapsed = recording[frameIndex].time;
        replaying = true;
        running = false;
    }

    std::size_t totalFrames() const { //total count of all frames
        return static_cast<std::size_t>(std::lround(sim.duration / sim.dt)) + 1;
    }


};

bool finished(const FluidSolver& sim) {
    return sim.time >= sim.duration - sim.dt * 0.25;
}

Demo& demoFor(GLFWwindow* window) {
    return *static_cast<Demo*>(glfwGetWindowUserPointer(window));
}

void rotate(Demo& demo, double dx, double dy) {
    demo.yaw += dx;
    demo.pitch = std::max(0.08, std::min(1.02, demo.pitch + dy));
}

void movePlacement(Demo& demo, int key) {
    const double increment = 0.10;
    double dx = 0, dy = 0, dz = 0;
    switch (key) {
        case GLFW_KEY_A: dx = -increment; break;
        case GLFW_KEY_D: dx =  increment; break;
        case GLFW_KEY_Q: dy = -increment; break;
        case GLFW_KEY_E: dy =  increment; break;
        case GLFW_KEY_W: dz = -increment; break;
        case GLFW_KEY_S: dz =  increment; break;
        default: return;
    }
    bool moved;
    if (demo.placement == Placement::source) {
        const auto& p = demo.sim.source();
        moved = demo.sim.setSourcePosition(p.x + dx, p.y + dy, p.z + dz);
    } else {
        const auto& p = demo.sim.sphere();
        moved = demo.sim.setSpherePosition(p.x + dx, p.y + dy, p.z + dz);
    }
    if (moved) demo.newRecording(false);
    demo.moveBlocked = !moved;
    demo.nextTitleUpdate = 0;
}

void keyPressed(GLFWwindow* window, int key, int, int action, int) {
    if (action == GLFW_RELEASE) return;
    Demo& demo = demoFor(window);
    switch (key) {
        case GLFW_KEY_LEFT:  rotate(demo, -0.12, 0); return;
        case GLFW_KEY_RIGHT: rotate(demo, 0.12, 0); return;
        case GLFW_KEY_UP:    rotate(demo, 0, 0.08); return;
        case GLFW_KEY_DOWN:  rotate(demo, 0, -0.08); return;
        case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(window, GLFW_TRUE); return;
        case GLFW_KEY_B:
            if (action == GLFW_PRESS) demo.showBoundary = !demo.showBoundary;
            return;

            //replay control keys
        case GLFW_KEY_COMMA: //last frame
            demo.seekFrame(static_cast<long>(demo.frameIndex) - 1);
            demo.nextTitleUpdate = 0;
            return;
        case GLFW_KEY_PERIOD: //next frame
            demo.seekFrame(static_cast<long>(demo.frameIndex) + 1);
            demo.nextTitleUpdate = 0;
            return;
        case GLFW_KEY_LEFT_BRACKET: //slow down
            if (action == GLFW_PRESS) demo.speedIndex = std::max(0, demo.speedIndex - 1);
            demo.nextTitleUpdate = 0;
            return;
        case GLFW_KEY_RIGHT_BRACKET: //speed up
            if (action == GLFW_PRESS) demo.speedIndex = std::min(4, demo.speedIndex + 1);
            demo.nextTitleUpdate = 0;
            return;
        case GLFW_KEY_SLASH: //toggle slider
            if (action == GLFW_PRESS) demo.enableSlider = !demo.enableSlider;
            demo.nextTitleUpdate = 0;
            return;
    }
    if (demo.placement != Placement::none) movePlacement(demo, key);
    if (action != GLFW_PRESS) return;
    if (key == GLFW_KEY_1 || key == GLFW_KEY_2) {
        demo.placement = key == GLFW_KEY_1 ? Placement::source : Placement::sphere;
        demo.running = false;
        demo.moveBlocked = false;
    } else if (key == GLFW_KEY_R) {
        demo.placement = Placement::none;
        demo.sim.reset();
        demo.newRecording(true);
    } else if (key == GLFW_KEY_P && finished(demo.sim)) {
        demo.placement = Placement::none;
        demo.startReplay();
    } else if (key == GLFW_KEY_SPACE) {
        demo.placement = Placement::none;
        if (finished(demo.sim) && demo.frameIndex + 1 == demo.recording.size())
            demo.startReplay();
        else
            demo.running = !demo.running;
    } else return;
    demo.previousTick = glfwGetTime();
    demo.nextTitleUpdate = 0;
}

bool onSlider(GLFWwindow* window, double x, double y) {
    int width, height;
    glfwGetWindowSize(window, &width, &height);
    const double bottom = height - sliderBottom, top = bottom - sliderHeight;
    return x >= sliderMargin - 8 && x <= width - sliderMargin + 8 && y >= top - 10 && y <= bottom + 10;
}

void scrubTo(GLFWwindow* window, Demo& demo, double x) {
    int width, height;
    glfwGetWindowSize(window, &width, &height);
    const double fraction = (x - sliderMargin) / (width - 2 * sliderMargin);
    demo.placement = Placement::none;
    demo.seekFrame(std::lround(fraction * (demo.totalFrames() - 1)));
    demo.nextTitleUpdate = 0;
}

void mouseButton(GLFWwindow* window, int button, int action, int) {
    Demo& demo = demoFor(window);
    glfwGetCursorPos(window, &demo.mouseX, &demo.mouseY);
    if (action == GLFW_RELEASE) {
        demo.dragging = demo.scrubbing = false;
        return;
    }
    if (demo.enableSlider && onSlider(window, demo.mouseX, demo.mouseY)) {
        demo.scrubbing = true;
        scrubTo(window, demo, demo.mouseX);
    } else {
        demo.dragging = true;
    }
}

void mouseMove(GLFWwindow* window, double x, double y) {
    Demo& demo = demoFor(window);
    if (demo.dragging) rotate(demo, (x - demo.mouseX) * 0.009, (y - demo.mouseY) * 0.006);
    demo.mouseX = x;
    demo.mouseY = y;
    if (demo.scrubbing) scrubTo(window, demo, x);
    else if (demo.dragging) rotate(demo, (x - demo.mouseX) * 0.009, (y - demo.mouseY) * 0.006);
}

// Store a unit sphere in a display list so every bead reuses the same mesh.
GLuint makeSphereMesh(int bands, int slices) {
    const GLuint mesh = glGenLists(1);
    glNewList(mesh, GL_COMPILE);
    for (int band = 0; band < bands; ++band) {
        glBegin(GL_QUAD_STRIP);
        for (int slice = 0; slice <= slices; ++slice) {
            const double longitude = 2 * pi * slice / slices;
            for (int edge = 0; edge < 2; ++edge) {
                const double latitude = pi * ((band + edge) / double(bands) - 0.5);
                const double x = std::cos(latitude) * std::cos(longitude);
                const double y = std::sin(latitude);
                const double z = std::cos(latitude) * std::sin(longitude);
                glNormal3d(x, y, z);
                glVertex3d(x, y, z);
            }
        }
        glEnd();
    }
    glEndList();
    return mesh;
}

void drawSphere(GLuint mesh, double x, double y, double z, double radius) {
    glPushMatrix();
    glTranslated(x, y, z);
    glScaled(radius, radius, radius);
    glCallList(mesh);
    glPopMatrix();
}

void drawTank(const FluidBox& box) {
    const double w = box.width, h = box.height, d = box.depth;
    const double corners[4][2] = {{0, 0}, {w, 0}, {w, d}, {0, d}};
    glDisable(GL_LIGHTING);
    glColor3ub(26, 62, 73);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1, 1);  // Leave the grid lines visible on the floor.
    glBegin(GL_QUADS);
    for (const auto& corner : corners) glVertex3d(corner[0], 0, corner[1]);
    glEnd();
    glDisable(GL_POLYGON_OFFSET_FILL);

    glColor3ub(43, 83, 91);
    glBegin(GL_LINES);
    for (int i = 1; i < 9; ++i) {
        const double x = w * i / 9, z = d * i / 9;
        glVertex3d(x, 0, 0); glVertex3d(x, 0, d);
        glVertex3d(0, 0, z); glVertex3d(w, 0, z);
    }
    glColor3ub(83, 121, 131);
    for (int i = 0; i < 4; ++i) {
        const double* a = corners[i];
        const double* b = corners[(i + 1) % 4];
        glVertex3d(a[0], 0, a[1]); glVertex3d(b[0], 0, b[1]);
        glVertex3d(a[0], h, a[1]); glVertex3d(b[0], h, b[1]);
        glVertex3d(a[0], 0, a[1]); glVertex3d(a[0], h, a[1]);
    }
    glEnd();
}

void rect(double x0, double y0, double x1, double y1) {
    glVertex2d(x0, y0); glVertex2d(x1, y0); glVertex2d(x1, y1); glVertex2d(x0, y1);
}

void drawSlider(GLFWwindow* window, const Demo& demo) { //draws the slider at the bottom of the window to show progress of the simulation
    if (demo.enableSlider == false) return;
    int width, height;
    glfwGetWindowSize(window, &width, &height);
    const double left = sliderMargin, right = width - sliderMargin;
    const double bottom = height - sliderBottom, top = bottom - sliderHeight;
    const double last = demo.totalFrames() - 1;
    const double recorded = left + (right - left) * (demo.recording.size() - 1) / last;
    const double played = left + (right - left) * demo.frameIndex / last;
    
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, width, height, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);

    glBegin(GL_QUADS);
    glColor3ub(43, 83, 91);
    rect(left, top, right, bottom);
    glColor3ub(83, 121, 131);
    rect(left, top, recorded, bottom);
    glColor3ub(65, 210, 227);
    rect(left, top, played, bottom);
    glColor3ub(255, 255, 255);
    rect(played - 5, top - 5, played + 5, bottom + 5);
    glEnd();

    glEnable(GL_DEPTH_TEST);
}

void draw(GLFWwindow* window, const Demo& demo, GLuint obstacleMesh, GLuint beadMesh) {
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    if (width == 0 || height == 0) return;
    const auto& sim = demo.sim;
    const auto& box = sim.box;
    const double aspect = double(width) / height;
    const double cy = std::abs(std::cos(demo.yaw)), sy = std::abs(std::sin(demo.yaw));
    // Fit the rotated box into the viewport, including on narrow windows.
    const double spanX = box.width * cy + box.depth * sy;
    const double spanY = box.height * std::cos(demo.pitch)
                       + (box.width * sy + box.depth * cy) * std::sin(demo.pitch);
    const double halfHeight = 0.55 * std::max(spanY, spanX / aspect);
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(-halfHeight * aspect, halfHeight * aspect, -halfHeight, halfHeight, -6, 6);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    const GLfloat lightDirection[] = {-0.5f, 0.8f, 1.0f, 0.0f};
    glLightfv(GL_LIGHT0, GL_POSITION, lightDirection);
    glRotated(demo.pitch * 180 / pi, 1, 0, 0);
    glRotated(-demo.yaw * 180 / pi, 0, 1, 0);
    glTranslated(-box.width / 2, -box.height / 2, -box.depth / 2);

    drawTank(box);
    glEnable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor3ub(204, 157, 106);
    const auto& sphere = sim.sphere();
    drawSphere(obstacleMesh, sphere.x, sphere.y, sphere.z, sphere.radius);
    glColor3ub(65, 210, 227);
    for (const auto& p : demo.recording[demo.frameIndex].particles)
        drawSphere(beadMesh, p.x, p.y, p.z, sim.radius);
    if (demo.showBoundary) {
        glColor4ub(255, 140, 50, 32);
        for (const auto& p : sim.boundaryParticles) drawSphere(beadMesh, p.x, p.y, p.z, sim.radius / 1.5f);
    }
    drawSlider(window, demo);
    glfwSwapBuffers(window);
}

void updateTitle(GLFWwindow* window, const Demo& demo) {
    const auto& sim = demo.sim;
    char title[256];
    if (demo.placement != Placement::none) {
        const bool source = demo.placement == Placement::source;
        const auto& s = sim.source();
        const auto& b = sim.sphere();
        std::snprintf(title, sizeof(title),
            "Place %s (%.2f, %.2f, %.2f) | %sA/D X, Q/E Y, W/S Z | 1 source, 2 sphere | Space continue",
            source ? "source" : "sphere", source ? s.x : b.x, source ? s.y : b.y,
            source ? s.z : b.z, demo.moveBlocked ? "Move blocked | " : "");
    } else {
        const auto& frame = demo.recording[demo.frameIndex];
        const char* action = finished(sim) && demo.frameIndex + 1 == demo.recording.size()
            ? "Complete (Space to replay)" : demo.running ? "Space pause" : "Paused (Space resume)";
        std::snprintf(title, sizeof(title),
            "Water Around an Obstacle | %s %.2f s %gx | %s | %zu particles, %d touched, %d boundary errors, "
            "%.1f%% compression | R restart | 1/2 place",
            demo.replaying ? "Replay" : "Run", frame.time, playbackSpeeds[demo.speedIndex], action, frame.particles.size(),
            frame.contacts, frame.errors, 100 * frame.compression);
    }
    glfwSetWindowTitle(window, title);
}

void tick(Demo& demo, double now) {
    const double delta = now - demo.previousTick;
    demo.previousTick = now;
    if (!demo.running) return;
    if (demo.replaying) {
        // A late redraw skips to the recorded time without stepping the solver.
        demo.elapsed += delta * playbackSpeeds[demo.speedIndex];
        while (demo.frameIndex + 1 < demo.recording.size() &&
               demo.recording[demo.frameIndex + 1].time <= demo.elapsed)
            ++demo.frameIndex;
        if (demo.frameIndex + 1 < demo.recording.size()) return;
        if (!finished(demo.sim)) { demo.replaying = false; demo.elapsed = 0; return; } //fix to allow replay to continue into a new run

    } else {
        demo.elapsed += std::min(delta, 0.12);
        while (demo.elapsed >= demo.sim.dt && !finished(demo.sim)) {
            demo.sim.step();
            demo.recordFrame();
            demo.elapsed -= demo.sim.dt;
        }
        if (!finished(demo.sim)) return;
    }
    demo.running = false;
    demo.nextTitleUpdate = 0;
}
}  // namespace

int main() {
    glfwSetErrorCallback([](int, const char* message) { std::cerr << message << '\n'; });
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
    GLFWwindow* window = glfwCreateWindow(1120, 640, "Water Around an Obstacle", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    Demo demo;
    glfwSetWindowUserPointer(window, &demo);
    glfwSetKeyCallback(window, keyPressed);
    glfwSetMouseButtonCallback(window, mouseButton);
    glfwSetCursorPosCallback(window, mouseMove);
    glClearColor(16 / 255.0f, 43 / 255.0f, 56 / 255.0f, 1);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_NORMALIZE);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    const GLfloat ambient[] = {0.34f, 0.34f, 0.34f, 1};
    const GLfloat diffuse[] = {0.77f, 0.77f, 0.77f, 1};
    const GLfloat specular[] = {0.32f, 0.32f, 0.32f, 1};
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambient);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, diffuse);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, specular);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 32);
    const GLuint obstacleMesh = makeSphereMesh(32, 48);
    const GLuint beadMesh = makeSphereMesh(8, 12);

    std::cout << "Drag or arrows: rotate | B: show boundary particles | Esc: quit\n"
              << "1: place source | 2: place sphere | A/D: X | Q/E: Y | W/S: Z\n"
              << "Moving starts a new setup at time zero. Space: pause/resume or replay a completed run.\n"
              << "P: play completed recording from the start | R: run again with current placement\n";
    demo.previousTick = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        const double now = glfwGetTime();
        tick(demo, now);
        if (now >= demo.nextTitleUpdate) {
            updateTitle(window, demo);
            demo.nextTitleUpdate = now + 0.1;
        }
        draw(window, demo, obstacleMesh, beadMesh);
        if (demo.running) glfwPollEvents();
        else glfwWaitEvents();
    }

    glDeleteLists(beadMesh, 1);
    glDeleteLists(obstacleMesh, 1);
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
