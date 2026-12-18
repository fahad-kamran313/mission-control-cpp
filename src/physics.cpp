// physics.cpp - A simple 2-D rocket simulation integrated once per second.
#include "physics.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr double KARMAN_LINE_M = 100000.0;  // edge of space announcement

// Throttle actually applied: planned thrust% limited by engine faults and temporary effects.
double currentThrottle(const FlightState& state, const LaunchConfig& config) {
    double throttle = config.thrustPercent / PERCENT * state.mods.thrustCap;
    if (state.mods.thrustTicksLeft > 0) {
        throttle *= state.mods.tempThrustMultiplier;
    }
    return std::min(1.0, throttle);
}

// Burn fuel for one tick and return the fraction of the tick the engine really fired (0..1).
// burn = burnRate * throttle * difficultyMultiplier * eventMultiplier * dt
double burnFuel(FlightState& state, const LaunchConfig& config) {
    state.fuelKg = std::max(0.0, state.fuelKg - state.mods.leakRateKgS * TICK_SECONDS);
    if (state.fuelKg <= 0.0 || state.throttle <= 0.0) {
        return 0.0;
    }
    double burn = config.rocket.burnRateKgS * state.throttle * config.difficulty.burnMultiplier;
    if (state.mods.burnTicksLeft > 0) {
        burn *= state.mods.burnMultiplier;
    }
    burn *= TICK_SECONDS;
    const double firedFraction = std::min(1.0, state.fuelKg / burn);
    state.fuelKg = std::max(0.0, state.fuelKg - burn);
    return firedFraction;
}

// Drag multiplier from bad weather, if still active.
double activeDragMultiplier(const FlightModifiers& mods) {
    return mods.dragTicksLeft > 0 ? mods.dragMultiplier : 1.0;
}

// Newton's second law in 2-D, then semi-implicit Euler: v += a*dt, h += v*dt.
void integrateMotion(FlightState& state, const LaunchConfig& config, double thrustN) {
    const double speed = speedOf(state);
    state.gravityMs2 = gravityAt(state.altitudeM);
    state.dynamicPressurePa = 0.5 * airDensityAt(state.altitudeM) * speed * speed;  // q = 1/2 rho v^2
    const double dragN = state.dynamicPressurePa * config.rocket.dragAreaM2 * activeDragMultiplier(state.mods);
    const double pitchRad = state.pitchDeg * DEG_TO_RAD;

    double ax = thrustN * std::cos(pitchRad) / state.massKg;
    double ay = thrustN * std::sin(pitchRad) / state.massKg - state.gravityMs2;
    if (speed > MIN_SPEED_FOR_DRAG) {  // drag points opposite to the velocity
        ax -= dragN * (state.velocityXMs / speed) / state.massKg;
        ay -= dragN * (state.velocityYMs / speed) / state.massKg;
    }
    state.velocityXMs += ax * TICK_SECONDS;
    state.velocityYMs += ay * TICK_SECONDS;
    state.altitudeM += state.velocityYMs * TICK_SECONDS;
}

// Keep the rocket on the pad until thrust beats weight; never go below ground.
void applyGround(FlightState& state) {
    if (state.altitudeM > 0.0) {
        state.liftedOff = true;
        return;
    }
    state.altitudeM = 0.0;
    if (!state.liftedOff) {
        state.velocityXMs = 0.0;
        state.velocityYMs = 0.0;
    }
}

// Count down every temporary effect by one tick.
void tickModifiers(FlightModifiers& mods) {
    mods.thrustTicksLeft = std::max(0, mods.thrustTicksLeft - 1);
    mods.dragTicksLeft = std::max(0, mods.dragTicksLeft - 1);
    mods.burnTicksLeft = std::max(0, mods.burnTicksLeft - 1);
}

// Remember the best altitude and speed of the flight.
void trackRecords(FlightState& state) {
    state.maxAltitudeM = std::max(state.maxAltitudeM, state.altitudeM);
    state.maxSpeedMs = std::max(state.maxSpeedMs, speedOf(state));
}

// True when 'value' went from below 'limit' to at/above it this tick.
bool crossedUp(double before, double after, double limit) {
    return before < limit && after >= limit;
}
}  // namespace

// Fuel the rocket and place it on the pad.
FlightState createInitialState(const LaunchConfig& config) {
    FlightState state;
    state.fuelKg = startingFuelKg(config.rocket, config.fuelPercent);
    state.massKg = config.rocket.dryMassKg + config.payload.massKg + state.fuelKg;
    state.lastMessage = "All systems GO. Ignition sequence start.";
    return state;
}

// Inverse-square law: g(h) = g0 * (R / (R + h))^2.
double gravityAt(double altitudeM) {
    const double ratio = EARTH_RADIUS_M / (EARTH_RADIUS_M + std::max(0.0, altitudeM));
    return G0 * ratio * ratio;
}

// Exponential atmosphere: rho(h) = rho0 * e^(-h / H); zero above the Karman line.
double airDensityAt(double altitudeM) {
    if (altitudeM >= ATMOSPHERE_TOP_M) {
        return 0.0;
    }
    return SEA_LEVEL_DENSITY * std::exp(-std::max(0.0, altitudeM) / SCALE_HEIGHT_M);
}

// Vertical until the tower is cleared, then pitch = launchAngle * (1 - progress) towards horizontal.
double pitchForAltitude(int launchAngleDeg, double altitudeM) {
    if (altitudeM < TOWER_CLEAR_ALTITUDE_M) {
        return VERTICAL_PITCH_DEG;
    }
    const double progress = std::min(1.0, (altitudeM - TOWER_CLEAR_ALTITUDE_M) /
                                              (GRAVITY_TURN_END_M - TOWER_CLEAR_ALTITUDE_M));
    return launchAngleDeg * (1.0 - progress);
}

// Pythagoras: |v| = sqrt(vx^2 + vy^2).
double speedOf(const FlightState& state) {
    return std::hypot(state.velocityXMs, state.velocityYMs);
}

// Advance the simulation by exactly one tick (one second).
void stepPhysics(FlightState& state, const LaunchConfig& config) {
    state.throttle = currentThrottle(state, config);
    const double firedFraction = burnFuel(state, config);
    const double thrustN = config.rocket.maxThrustN * state.throttle * firedFraction;
    if (firedFraction <= 0.0) {
        state.throttle = 0.0;  // engines are silent without fuel
    }
    state.massKg = config.rocket.dryMassKg + config.payload.massKg + state.fuelKg;
    state.pitchDeg = pitchForAltitude(config.launchAngleDeg, state.altitudeM);
    integrateMotion(state, config, thrustN);
    applyGround(state);
    tickModifiers(state.mods);
    state.timeSec += 1;
    trackRecords(state);
}

// Choose a short status message when the rocket passes a milestone.
void updateMilestone(FlightState& state, double prevAltitude, double prevPressure, double prevFuel) {
    if (prevAltitude <= 0.0 && state.altitudeM > 0.0) {
        state.lastMessage = "LIFTOFF! We have liftoff!";
    } else if (crossedUp(prevAltitude, state.altitudeM, TOWER_CLEAR_ALTITUDE_M)) {
        state.lastMessage = "Tower cleared. Beginning pitch-over manoeuvre.";
    } else if (!state.passedMaxQ && prevPressure > MAXQ_ANNOUNCE_PA &&
               state.dynamicPressurePa < prevPressure) {
        state.passedMaxQ = true;
        state.lastMessage = "Max-Q passed. Peak aerodynamic stress is behind us.";
    } else if (crossedUp(prevAltitude, state.altitudeM, KARMAN_LINE_M)) {
        state.lastMessage = "Crossed the Karman line - welcome to space!";
    } else if (prevFuel > 0.0 && state.fuelKg <= 0.0) {
        state.lastMessage = "MECO - main engine cut-off. Tanks are dry.";
    }
}

// Check the end conditions in priority order.
void updateOutcome(FlightState& state) {
    if (state.outcome != Outcome::InFlight) {
        return;
    }
    if (state.dynamicPressurePa > MAX_DYNAMIC_PRESSURE_PA) {
        endFlight(state, Outcome::Crashed, "Structural failure: air pressure exceeded the Max-Q limit.");
    } else if (state.altitudeM >= ORBIT_ALTITUDE_M && state.velocityXMs >= ORBIT_VELOCITY_MS) {
        endFlight(state, Outcome::Orbit, "Stable orbit achieved. Payload deployed!");
    } else if (state.liftedOff && state.altitudeM <= 0.0) {
        endFlight(state, Outcome::Crashed, "The vehicle impacted the ground.");
    } else if (!state.liftedOff && state.timeSec >= PAD_TIMEOUT_SECONDS) {
        endFlight(state, Outcome::Aborted, "Thrust-to-weight below 1.0: the rocket never left the pad.");
    } else if (state.fuelKg <= 0.0 && state.velocityYMs <= 0.0) {
        endFlight(state, Outcome::OutOfFuel, "Fuel exhausted before orbit. The rocket is falling back.");
    } else if (state.timeSec >= MAX_FLIGHT_SECONDS) {
        endFlight(state, Outcome::Aborted, "Range safety time limit reached. Flight terminated.");
    }
}

// Finish the flight with an outcome and an explanation.
void endFlight(FlightState& state, Outcome outcome, const std::string& reason) {
    state.outcome = outcome;
    state.endReason = reason;
    state.lastMessage = reason;
}

// Human-readable outcome title for the ending screen.
const char* outcomeTitle(Outcome outcome) {
    switch (outcome) {
        case Outcome::Orbit: return "ORBIT REACHED";
        case Outcome::OutOfFuel: return "OUT OF FUEL";
        case Outcome::Crashed: return "CRASHED";
        case Outcome::Aborted: return "ABORTED";
        case Outcome::InFlight: break;
    }
    return "IN FLIGHT";
}

// Compact outcome code stored in the CSV file.
const char* outcomeCode(Outcome outcome) {
    switch (outcome) {
        case Outcome::Orbit: return "ORBIT";
        case Outcome::OutOfFuel: return "OUT_OF_FUEL";
        case Outcome::Crashed: return "CRASHED";
        case Outcome::Aborted: return "ABORTED";
        case Outcome::InFlight: break;
    }
    return "IN_FLIGHT";
}

// Remaining fuel as a percentage of tank capacity.
double fuelPercentLeft(const FlightState& state, const Rocket& rocket) {
    return state.fuelKg / rocket.fuelCapacityKg * PERCENT;
}
