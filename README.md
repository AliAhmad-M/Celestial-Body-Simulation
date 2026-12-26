# Gravity Simulation

An interactive 3D N-body gravitational simulation built in C with [raylib](https://www.raylib.com/).

## Project Structure

```text
├── main.c                      # Entry point and optional CLI flags
├── bodies/
│   ├── celestial_body.h        # CelestialBody struct & solver API
│   └── celestial_body.c        # Pairwise Newtonian gravity + Verlet integrator
├── vector3/
│   ├── vector3.h / .c          # Core 3D vector utilities used by the solver
├── engine/
│   ├── engine.h / .c           # Simulation loop, fixed timestep, prediction, energy telemetry
│   ├── scenarios.h / .c        # Preset orbital systems
│   ├── render.h / .c           # GLSL shader, spacetime grid, trails, glow, starfield
│   ├── camera_controller.h/.c  # Smooth orbit/pan/follow camera
│   ├── interaction.h / .c      # Ray picking, drag-to-launch, shortcuts
│   └── vmath.h                 # Inline value-type vector & color helpers
└── ui/
    ├── ui.h / .c               # Custom immediate-mode UI toolkit
    └── hud.h / .c              # Control panel, body inspector, toasts, help modal
```

## Building

Open `Gravity Simulation.sln` in Visual Studio (2022/2026, `v143` toolset) with `raylib` installed via vcpkg (`x64-windows`), or build from the command line:

```powershell
MSBuild "Gravity Simulation.sln" /p:Configuration=Release /p:Platform=x64
```

