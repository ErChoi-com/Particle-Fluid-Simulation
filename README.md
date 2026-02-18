# SPH Fluid Simulation with Ray Tracing

Real-time 3D fluid simulation using Smoothed Particle Hydrodynamics (SPH) with GPU ray tracing in OpenGL.

## Features

- SPH fluid physics with pressure, viscosity, and cohesion
- GPU ray tracing with reflections, shadows, ambient occlusion
- Interactive ray casting modes to push/pull/explode particles
- Spatial hashing for neighbor lookups
- OpenMP parallelization

## Demo

![Fluid Simulation Demo](src/simulation-video.gif)

~3200 particles in a bounded box with pressure, viscosity, surface tension, and gravity.

## Requirements

- g++ with C++17
- GLFW 3
- GLAD
- GLM
- OpenMP

## Building

VS Code: `Ctrl+Shift+B` or run the "Build and Run" task.

Manual:
```bash
g++ -g -std=c++17 -I./include -L./lib src/sim.cpp src/glad.c -lglfw3dll -lopengl32 -fopenmp -o sim.exe
./sim.exe
```

## Controls

### Camera & Interaction

| Input | Action |
|-------|--------|
| Left Mouse + Drag | Rotate camera (in NONE mode) / Apply force (in other modes) |
| Right Click | Cycle through ray modes |
| Scroll Wheel | Zoom in/out |
| R | Reset simulation |
| ESC | Exit |
| Tab | Toggle ray debug |

### Ray Modes

| Key | Mode |
|-----|------|
| 1 | Camera |
| 2 | Select - drag particles |
| 3 | Push - repel particles |
| 4 | Pull - attract particles |
| 5 | Explode - radial force |
| 6 | Vortex - swirl particles |

### Ray Settings

| Input | Action |
|-------|--------|
| Up/Down | Force strength |
| Left/Right | Effect radius |

### Ray Tracing

| Input | Action |
|-------|--------|
| F1 | Toggle reflections |
| F2 | Toggle shadows |
| F3/F4 | Max bounces |
| F5/F6 | Ambient occlusion |

## Project Structure

```
include/
    glad/
    GLFW/
    glm/
    KHR/
lib/
src/
    sim.cpp
    config.h
    particle.h
    fluid_simulation.h
    renderer.h
    shaders.h
    raycasting.h
    glad.c
```

## Configuration

Simulation parameters in [config.h](src/config.h):

| Parameter | Default | Description |
|-----------|---------|-------------|
| particle_number | 3200 | Particle count |
| gravity | -200.0 | Gravity |
| box_size | 3.0 | Box dimensions |
| particle_radius | 0.07 | Collision radius |
| elasticity | 1.0005 | Bounce |

SPH parameters in [fluid_simulation.h](src/fluid_simulation.h):

| Parameter | Default | Description |
|-----------|---------|-------------|
| REST_DENSITY | 500.0 | Target density |
| GAS_CONSTANT | 5000.0 | Pressure stiffness |
| VISCOSITY | 10.0 | Viscosity |
| COHESION | 5.0 | Surface tension |

## Technical Details

### SPH Algorithm

1. Spatial hashing for O(n) neighbor queries
2. Density via Poly6 kernel
3. Pressure from equation of state
4. Viscosity smoothing kernel
5. Semi-implicit Euler integration

### Ray Tracing

Fragment shader ray tracing with ray-sphere and ray-box intersections. Supports reflections, shadows, and ambient occlusion.