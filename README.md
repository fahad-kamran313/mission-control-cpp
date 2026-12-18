# MISSION CONTROL: Flight Director

**MISSION CONTROL: Flight Director** is a cross-platform C++17 terminal space-launch simulation game built using **only the C++ Standard Library** (zero external dependencies) for a University Programming Fundamentals (PF) lab project.

Step into the shoes of a space agency Flight Director: pick a launch vehicle and payload, choose your fuel load, engine throttle, and pitch-over angle, and monitor a live in-place ANSI-coloured ASCII launch animation. Real-time 2-D physics determines whether your spacecraft reaches Low Earth Orbit, while mid-flight anomalies pause telemetry and force high-stakes command decisions.

---

## ASCII Preview

```text
+==============================================================================+
| MISSION CONTROL :: Falcon-X + GPS Sat                         HARD   T+03:03 |
+==============================+===============================================+
|  .    .                      |                                               |
|              .               | ALTITUDE     120.72 km                        |
| .            /\              | TO ORBIT     [####################] 100%      |
|             |  |             |                                               |
|             |[]|       .     | SPEED        3,300 m/s                        |
|.            /||\             | HORIZONTAL   3,050 m/s  [############]        |
|     **      \##/             | VERTICAL     +1,261 m/s                       |
| *            ''              |                                               |
|                      * .     | FUEL         [#-------------------] 6%        |
|   .     .     .              | THROTTLE     59%                              |
|               *              | PITCH        6 deg                            |
|.                        .    | AIR STRESS   0.0 kPa    [------------]        |
|                              | GRAVITY      9.45 m/s2                        |
|  ..                   .    ..| MASS         14,340 kg                        |
|          .          *     .  |                                               |
|         *                    | STATUS       POWERED ASCENT | ENG LIMIT       |
+==============================+===============================================+
| > Stable orbit achieved. Payload deployed!                                   |
+==============================================================================+
```

---

## Features

- **Main Menu & Boxed Colour UI** — Clean ANSI-coloured frames (`green` for nominal/orbit, `yellow` for cautions, `red` for hazards) across **New Launch**, **Mission Log**, **Leaderboard**, **How to Play**, and **Exit**.
- **3 Distinct Launch Vehicles** — Stored in a constant array of structs (`Sparrow I`, `Falcon-X`, `Titan Heavy`), each with its own dry mass, thrust, fuel tank capacity, burn rate, aerodynamic drag area, and launch cost.
- **4 Payloads** — `Weather Sat`, `GPS Sat`, `Telescope`, and `Crew Capsule`, ranging from light low-reward satellites to heavy crewed spacecraft.
- **Bulletproof Launch Configuration** — Set fuel load (`10–100%`), throttle (`50–100%`), and launch angle (`45–90°`), with live Thrust-to-Weight (`T/W`) feedback and strict input validation that rejects letters, empty lines, and out-of-range numbers without crashing.
- **2-D Ascent Physics Engine (`1 tick = 1 s`)** — Inverse-square gravity $g(h) = g_0 (R / (R + h))^2$, exponential atmospheric density $\rho(h) = \rho_0 e^{-h/H}$, aerodynamic drag and Max-Q structural limits, mass loss from fuel consumption, and an altitude-driven gravity-turn pitch program.
- **Flicker-Free In-Place ASCII Animation** — Uses ANSI cursor positioning (`ESC[H`) and Windows `ENABLE_VIRTUAL_TERMINAL_PROCESSING` so the launch tower, clouds, stars, flickering exhaust plume, and telemetry bars update smoothly in place with zero scrolling spam.
- **5 Random Mid-Flight Events** — *Engine Chamber Pressure Anomaly*, *Propellant Feed Line Leak*, *Severe Upper-Air Wind Shear*, *Solar Flare Radiation Burst*, and *Favourable Jetstream Tailwind*, each offering 2–3 tactical choices with risk/reward trade-offs.
- **4 Distinct Outcomes & Custom ASCII Ending Art** — `ORBIT REACHED`, `OUT OF FUEL`, `CRASHED`, and `ABORTED`, followed by a full flight report and itemized score breakdown.
- **Difficulty Levels (`Easy` / `Normal` / `Hard`)** — Scales event frequency, maximum events per flight, propellant burn rate, failure risk, and final score multiplier.
- **Persistent CSV Storage & Top-10 Leaderboard** — Every mission is saved to `data/missions.csv`. Missing files and corrupted rows are handled gracefully with clear warnings.

---

## Build & Run Instructions

### Prerequisites
- A C++17 compiler:
  - **Windows**: `g++` via [MinGW-w64 / WinLibs](https://winlibs.com/) (make sure `mingw64\bin` is in your `PATH`), plus `gdb` for debugging.
  - **Linux**: `sudo apt install build-essential gdb`
  - **macOS**: `xcode-select --install`

### Option A — Command Line (Windows, Linux, macOS)

From the project root folder (`mission-control-cpp`):

```bash
g++ -std=c++17 -Wall -Wextra -O2 src/*.cpp -o missioncontrol
```

Run the game:

```powershell
# Windows (PowerShell / Command Prompt)
.\missioncontrol.exe
```

```bash
# Linux / macOS
./missioncontrol
```

### Option B — One-Click Build & Run in VS Code

1. Open VS Code and select **File → Open Folder...**, then choose the `mission-control-cpp` directory.
2. **Build only**: Press **`Ctrl+Shift+B`** (runs the default build task `Build Mission Control` from `.vscode/tasks.json`).
3. **Run / Debug with one click**: Open the **Run and Debug** sidebar (`Ctrl+Shift+D`) and click the green **Play** button (`F5`) next to **`Run / Debug Mission Control (gdb)`** (defined in `.vscode/launch.json`), or run **Terminal → Run Task... → `Run Mission Control`** to play inside the integrated terminal.

---

## How to Play

1. **Choose `New Launch`** from the main menu and enter your Flight Director callsign.
2. **Select Difficulty, Rocket, and Payload**:
   - Match your rocket to the payload! `Sparrow I` is cheap (`$25M`, small cost penalty) and ideal for `Weather Sat` or `GPS Sat`, whereas `Crew Capsule` (`6,500 kg`) needs `Falcon-X` or `Titan Heavy`.
3. **Set Flight Parameters**:
   - **Fuel Load (`10–100%`)**: More fuel gives longer burn time, but increases liftoff weight.
   - **Thrust (`50–100%`)**: Check **Liftoff T/W** on the Launch Summary screen — it **must be above `1.0`** (aim for `1.3–1.8`) or the rocket cannot leave the pad! Too much thrust at a shallow angle can exceed the **Air Stress (Max-Q)** structural limit (`60 kPa`) and destroy the vehicle.
   - **Launch Angle (`45–90°`)**: After clearing the `200 m` launch tower, the rocket pitches smoothly from your launch angle toward horizontal.
     - Too steep (`88–90°` on tight fuel): climbs high (`>120 km`) but falls short of horizontal orbital velocity (`2,400 m/s`) → `OUT OF FUEL`.
     - Too shallow (`45–55°`): stays in dense lower air too long → `CRASHED` (Max-Q structural failure).
     - **Sweet spot**: **`70°–82°`** with **`80–100%` fuel** and **`75–90%` thrust**.
4. **Handle Mid-Flight Anomalies**:
   - Safe choices cap thrust, throttle back temporarily, or seal leaks for steady decision points.
   - Bold choices risk vehicle loss or payload damage for higher point bonuses.
   - You can always trigger the **Launch Abort System** during critical failures to save half your altitude points.
5. **Reach Orbit**: Achieve **Altitude ≥ `120 km`** and **Horizontal Velocity ≥ `2,400 m/s`** simultaneously!

---

## Project Structure

```text
mission-control-cpp/
├── .vscode/
│   ├── launch.json      # One-click Run / Debug configuration (F5)
│   └── tasks.json       # One-click g++ C++17 build & run tasks (Ctrl+Shift+B)
├── data/
│   ├── .gitkeep         # Keeps data directory tracked in Git
│   └── missions.csv     # Created automatically at runtime to store mission history
├── src/
│   ├── main.cpp         # Entry point, main menu, launch setup, live simulation loop
│   ├── rocket.h/.cpp    # Rocket, Payload, Difficulty structs & constant data tables
│   ├── physics.h/.cpp   # 2-D gravity, exponential atmosphere, drag, fuel burn, outcomes
│   ├── events.h/.cpp    # 5 random mid-flight events, risk rolls, and effects
│   ├── score.h/.cpp     # Itemized mission score breakdown and multipliers
│   ├── ui.h/.cpp        # ANSI boxes, tables, live ASCII launch animation, ending art
│   ├── storage.h/.cpp   # CSV persistence, corrupt-line recovery, top-10 leaderboard
│   └── utils.h/.cpp     # Cross-platform ANSI setup, safe input validation, formatting, RNG
├── .gitignore           # Excludes compiled binaries and local runtime CSV saves
├── PLAN.md              # Architecture, data structures, physics formulas, and checklist
└── README.md            # Documentation, preview, build/run guide, and gameplay tips
```
