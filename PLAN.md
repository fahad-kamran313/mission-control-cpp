# MISSION CONTROL: Flight Director — Project Plan

A terminal space-launch game written in C++17 using only the standard library.
The player is the flight director: choose a rocket, payload and difficulty,
configure the launch, then watch a live ASCII launch decided by simple physics.
Random in-flight events force decisions. Every mission is saved to a CSV file
and ranked on a leaderboard.

---

## 1. Architecture

```mermaid
flowchart TD
    main["main.cpp<br/>menus, launch flow, flight loop"] --> ui["ui.cpp<br/>boxes, menus, live frame, endings"]
    main --> physics["physics.cpp<br/>gravity, drag, thrust, outcome"]
    main --> events["events.cpp<br/>5 random events + choices"]
    main --> storage["storage.cpp<br/>CSV save / load / leaderboard"]
    main --> score["score.cpp<br/>score breakdown"]
    physics --> rocket["rocket.cpp<br/>rocket / payload / difficulty tables"]
    events --> physics
    events --> ui
    ui --> utils["utils.cpp<br/>ANSI, input validation, RNG, formatting"]
    storage --> utils
```

Flow of one mission:

```mermaid
flowchart LR
    A[Main menu] --> B[Director name] --> C[Difficulty] --> D[Rocket] --> E[Payload]
    E --> F[Fuel / thrust / angle] --> G[Confirm + countdown] --> H[Flight loop]
    H -->|each tick| I[Physics step] --> J[Milestones] --> K[Outcome check] --> L[Random event?] --> M[Redraw frame]
    M --> H
    H -->|finished| N[Ending art + score] --> O[Save to CSV] --> A
```

## 2. File list

| File | Responsibility |
|------|----------------|
| `src/main.cpp` | Command-line options, main menu, launch configuration, flight loop |
| `src/utils.h/.cpp` | ANSI colours, terminal control, sleep, safe input (`readInt`, `readName`), parsing, formatting, `Random` wrapper around `<random>` |
| `src/rocket.h/.cpp` | `Rocket`, `Payload`, `DifficultySettings`, `LaunchConfig` structs; constant arrays of rockets/payloads/difficulties; thrust-to-weight helper |
| `src/physics.h/.cpp` | Physics constants, `FlightState`, `FlightModifiers`, gravity/air density/pitch functions, one-tick integration, milestone messages, outcome detection |
| `src/events.h/.cpp` | Five random events, each with 2–3 choices, risk rolls and effects |
| `src/score.h/.cpp` | `ScoreBreakdown` and score calculation (extra small module to keep scoring rules in one place) |
| `src/ui.h/.cpp` | Banner, boxed menus, tables, live flight frame, event box, four ending screens, mission log, leaderboard, help |
| `src/storage.h/.cpp` | `MissionRecord`, append to `data/missions.csv`, tolerant loading (missing / corrupted lines), top-10 sorting |
| `.vscode/tasks.json`, `.vscode/launch.json` | One-click build / run / debug |

## 3. Data structures

```cpp
struct Rocket  { name, description, dryMassKg, maxThrustN, fuelCapacityKg, burnRateKgS, dragAreaM2, costMillions };
struct Payload { name, description, massKg, rewardPoints };
struct DifficultySettings { level, name, eventChancePerSecond, burnMultiplier, riskMultiplier, maxEvents, scoreMultiplier };
struct LaunchConfig { directorName, rocket, payload, difficulty, fuelPercent, thrustPercent, launchAngleDeg };

struct FlightModifiers { thrustCap, tempThrustMultiplier/ticks, dragMultiplier/ticks, burnMultiplier/ticks, leakRateKgS, payloadDamaged };
struct FlightState { timeSec, altitudeM, velocityXMs, velocityYMs, fuelKg, massKg, pitchDeg, throttle,
                     dynamicPressurePa, gravityMs2, maxAltitudeM, maxSpeedMs, liftedOff, passedMaxQ,
                     decisionPoints, eventsTriggered, lastEventTime, mods, outcome, endReason, lastMessage };

enum class Outcome { InFlight, Orbit, OutOfFuel, Crashed, Aborted };
struct ScoreBreakdown { altitudePoints, fuelPoints, payloadPoints, orbitBonus, decisionPoints, costPenalty, multiplier, total };
struct MissionRecord  { date, director, difficulty, rocket, payload, outcome, maxAltitudeKm, maxSpeedMs, fuelLeftPercent, flightTimeSec, score };
```

* Rockets, payloads and difficulties live in **constant arrays of structs** (`ROCKETS[3]`, `PAYLOADS[4]`, `DIFFICULTIES[3]`).
* Missions loaded from disk live in a **`std::vector<MissionRecord>`**.
* No global variables except constants. Fast-mode flag and RNG are created in `main` and passed by reference.

## 4. Physics model (1 tick = 1 second, semi-implicit Euler)

| Quantity | Formula |
|----------|---------|
| Gravity | `g(h) = g0 * (R / (R + h))^2`, g0 = 9.81 m/s², R = 6 371 km |
| Air density | `rho(h) = 1.225 * e^(-h / 8500)` (zero above 100 km) |
| Dynamic pressure | `q = 0.5 * rho * v^2` |
| Drag | `D = q * CdA` (opposite to velocity) |
| Throttle | `thrust% * thrustCap * temporaryMultiplier` |
| Thrust | `T = maxThrust * throttle` |
| Fuel burn | `burn = burnRate * throttle * difficultyBurn * eventBurn * dt` (+ leak) |
| Mass | `m = dryMass + payloadMass + fuel` |
| Pitch program | vertical until 200 m (tower), then `pitch = launchAngle * (1 - progress)`; progress goes 0→1 between 200 m and the gravity-turn end altitude |
| Acceleration | `ax = (T cosθ - D vx/v) / m`, `ay = (T sinθ - D vy/v) / m - g` |
| Integration | `v += a*dt`, then `h += vy*dt` |

Outcomes:
* **ORBIT REACHED** — altitude ≥ 120 km **and** horizontal speed ≥ 2 400 m/s (game-scaled orbital speed).
* **OUT OF FUEL** — tanks empty and the rocket reaches apogee before orbit.
* **CRASHED** — dynamic pressure above the Max-Q limit (structural failure), ground impact, or a failed risky choice.
* **ABORTED** — player aborts during an event, thrust-to-weight < 1 (never leaves pad), or range-safety time limit.

## 5. Scoring

```
base  = altitudePts (4 per km, max 120 km)  * outcome factor (crash 0.25, abort 0.5)
      + fuelPts      (10 per % fuel left, orbit only)
      + payloadPts   (payload reward, halved if damaged, orbit only)
      + orbitBonus   (1000, orbit only)
      + decisionPts  (from event choices, can be negative)
      - costPenalty  (2 per $1M of rocket cost)
total = max(0, base * difficultyMultiplier)   // Easy 1.0, Normal 1.5, Hard 2.0
```

## 6. Random events

| Event | Choices |
|-------|---------|
| Engine fault | Shut down engine (thrust capped 75%) / Push through (explosion risk) / Abort |
| Fuel leak | Seal tank (lose 12% fuel now) / Ignore (continuous leak) / Abort |
| Bad weather (below 15 km) | Hold course (more drag) / Throttle down (less thrust) / Punch through (loss-of-control risk) |
| Solar flare | Shield payload (less thrust) / Ignore (risk payload damage) |
| Perfect tailwind | Ride it (+120 m/s) / Save fuel (lower burn for 25 s) |

Difficulty changes event chance per second, max events, risk multiplier and fuel burn.

## 7. Task checklist

- [x] Check compiler (g++ 16.2 MinGW-w64 found) and git
- [x] Write PLAN.md
- [ ] Project skeleton, `.vscode/tasks.json`, `.vscode/launch.json`
- [ ] utils module
- [ ] rocket data module
- [ ] physics module (+ tuning harness)
- [ ] UI module
- [ ] events module
- [ ] score + storage modules
- [ ] main loop
- [ ] Compile with `-Wall -Wextra` — zero warnings
- [ ] Test: every outcome, bad input, missing/corrupted file, all events
- [ ] README.md, .gitignore
- [ ] Git commits per milestone, public GitHub repo `mission-control-cpp`
