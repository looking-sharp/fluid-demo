# fluidDemo

## Building

You will need an installation of CMake and a C++ compiler to build the project. Install CMake from their [official website](https://cmake.org/download/), or use your system's package manager. For example, on Debian distributions, you can install CMake with:

```bash
sudo apt-get update
sudo apt-get install cmake
```

After installing CMake, you can build the project by first creating a build directory and navigating into it:

```bash
mkdir build
cd build
```

Then, run CMake to configure the project and generate the build files:

```bash
cmake ..
```

**Note**: Some Linux distributions do not have all the required libraries out-of-box to build GLFW. GLFW will report such libraries at this step for which you will need to install as-needed.

Depending on your operating system, the generated build files will differ. On Linux and macOS, CMake will generate Makefiles by default, while on Windows, it will generate Visual Studio solution files.

### Linux and macOS

To build the project on Linux or macOS, you can use the following command from the build directory:

```bash
make
```

### Windows

Open the generated Visual Studio solution file (`.sln` or `.slnx`) in the build directory. Build by right-clicking on `fluidDemo` in the Solution Explorer and selecting "Build".

## Running the Program

The program takes a single command-line argument, which is the path to a PLY file. You can run the program from the command line as follows:

```bash
./fluid_demo
```

You may also run the program in an IDE of your choice. Be sure to set command line arguments there.


### Controls

- Left-click and drag or arrow keys to rotate view.
- B to toggle boundry particle rendering