# Water Around an Obstacle

A four-second 3D particle simulation based on *Position Based Fluids*. Water falls from a source, strikes a sphere and spreads across the floor. The program opens its own window and takes no model file or command-line arguments.

## Build and run

Use CMake 3.16 or later, a C++14 compiler and a desktop OpenGL driver. The GLFW source is included. OpenMP is optional. On macOS, install the Xcode Command Line Tools and CMake. On Windows, use a C++ installation of Visual Studio and CMake. Linux also needs the development packages for OpenGL and the GLFW window backends that you enable.

From this directory:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

On macOS and Linux with the default single-configuration generator, run `./build/fluid_demo`. With Visual Studio on Windows, run `.\build\Release\fluid_demo.exe`.

## Controls

| Action | Keys |
| --- | --- |
| Rotate the view | Drag with the left mouse button or use the arrow keys |
| Show or hide the stationary wall particles | `B` |
| Select the water source or sphere for placement | `1` for the source, `2` for the sphere |
| Move the selected object | `A`/`D` for x, `Q`/`E` for height, `W`/`S` for z |
| Pause or resume | `Space` |
| Replay a completed run from its first frame | `P`, or `Space` at the end |
| Simulate again with the current placement | `R` |
| Close the window | `Esc` |

### In Replay Mode
| Action | Keys |
| --- | --- |
| Change frame | Click and drag slider or `,` for previous frame and `.` for next frame |
| Change replay speed | `[` for slower speed and `]` for faster speed |

Selecting an object pauses the scene. Moving it starts a new recording at time zero. Press Space to run the new setup. The title bar shows the current mode, particle count, sphere contacts and boundary errors.

## Check the solver

From the build directory, run `ctest -C Release --output-on-failure`. The test checks the emitted particle count and collision geometry at each step. It also compares repeated runs, different numbers of density corrections, an offset placement and a larger particle count. To build without OpenMP, add `-DFLUID_ENABLE_OPENMP=OFF` to the configuration command.

## Report

Open `report/report.pdf` to read the report. To rebuild it, run `latexmk -pdf report.tex` from `report/` in a TeX installation with the ACM `acmart` class, or run `tectonic report.tex` using its TeX bundle.
