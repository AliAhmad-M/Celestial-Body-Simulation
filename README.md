# Gravity Simulation

An interactive 3D N-body gravitational simulation built in C with [raylib](https://www.raylib.com/), featuring a real-time warped spacetime grid, custom GLSL lighting, orbital trajectory prediction, and a built-in immediate-mode HUD.

## Highlights

- **Unchanged Core Physics** — Pairwise Newtonian gravity ($F = G M m / r^2$) integrated with position Verlet ($x(t + \Delta t) = 2x(t) - x(t - \Delta t) + a\,\Delta t^2$) at a fixed 60 Hz timestep (`SIM_DT = 1/60`), with live total-energy drift telemetry.
- **Interactive Sandbox** — Left-drag on empty space to slingshot-launch new bodies with live trajectory preview, `Shift + Click` to spawn into a circular orbit around the dominant mass, click any body to inspect or live-edit its properties, or drag bodies directly in 3D space.
- **7 Built-In Scenarios** — Sun & Earth, Solar System (with Earth's Moon), Binary Stars, Chenciner–Montgomery Figure-Eight three-body choreography, randomized Debris Disk, Stellar Flyby, and Empty Space.
- **Visual Overhaul** — Custom GLSL 330 multi-star lighting & rim-lit planet shader, additive star corona & planet glow, 3D starfield, tapered ribbon orbit trails, dashed future-path prediction, and a customizable spacetime curvature grid with four color palettes (`Classic`, `Neon`, `Ember`, `Mono`).
- **Custom Immediate-Mode UI** — Zero external UI dependencies: collapsible sections, logarithmic sliders, toggles, color swatches, scrollable panels, tooltips, toast notifications, and a shortcut overlay built directly on raylib 2D.

## Controls

### Mouse
| Input | Action |
| --- | --- |
| Left click body | Select & inspect body |
| Left drag body | Reposition body in space |
| Left drag empty space | Slingshot-launch a new body (with live orbit preview) |
| `Shift` + Left click empty space | Spawn body on a circular orbit around the dominant mass |
| Right drag | Orbit camera |
| Middle drag / `Shift` + Right drag | Pan camera |
| Scroll wheel | Zoom in / out |

### Keyboard
| Key | Action |
| --- | --- |
| `Space` / `.` | Pause / single physics step |
| `[` / `]` | Decrease / increase time scale (`0.1x` – `16x`) |
| `1` – `7` | Switch scenario |
| `R` / `C` | Reset scenario / reset camera |
| `WASD` / `Q` `E` | Pan / yaw camera |
| `F` / `Del` / `Esc` | Follow / delete / deselect body |
| `G` / `T` / `P` / `V` / `L` | Toggle grid / trails / prediction / velocity vectors / labels |
| `M` | Toggle inelastic collision merging |
| `H` / `Tab` | Hide / show UI |
| `F11` | Toggle borderless fullscreen |
| `?` / `F1` | Open shortcuts overlay |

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

