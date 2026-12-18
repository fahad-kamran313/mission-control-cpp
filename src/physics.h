// physics.h - Flight state, physics constants and the one-second simulation step.
#ifndef PHYSICS_H
#define PHYSICS_H

#include <string>

#include "rocket.h"

// ---------- Physical constants ----------
constexpr double TICK_SECONDS = 1.0;              // one simulation step = one second
constexpr double G0 = 9.81;                       // gravity at sea level (m/s^2)
constexpr double EARTH_RADIUS_M = 6371000.0;      // mean Earth radius (m)
constexpr double SEA_LEVEL_DENSITY = 1.225;       // air density at sea level (kg/m^3)
constexpr double SCALE_HEIGHT_M = 8500.0;         // density drops by e every 8.5 km
constexpr double ATMOSPHERE_TOP_M = 100000.0;     // treat air as zero above the Karman line
constexpr double PI = 3.14159265358979323846;
constexpr double DEG_TO_RAD = PI / 180.0;
constexpr double MIN_SPEED_FOR_DRAG = 0.1;        // avoid dividing by ~0 when at rest

// ---------- Mission rules ----------
constexpr double ORBIT_ALTITUDE_M = 120000.0;     // target altitude
constexpr double ORBIT_VELOCITY_MS = 2400.0;      // game-scaled horizontal orbital speed
constexpr double MAX_DYNAMIC_PRESSURE_PA = 60000.0; // airframe breaks above this (Max-Q limit)
constexpr double MAXQ_ANNOUNCE_PA = 10000.0;      // only announce Max-Q if pressure got this high
constexpr double TOWER_CLEAR_ALTITUDE_M = 200.0;  // fly straight up until clear of the tower
constexpr double GRAVITY_TURN_END_M = 130000.0;   // pitch reaches horizontal at this altitude
constexpr double VERTICAL_PITCH_DEG = 90.0;
constexpr int PAD_TIMEOUT_SECONDS = 5;            // no liftoff after this -> launch scrubbed
constexpr int MAX_FLIGHT_SECONDS = 900;           // range-safety time limit

// Result of a flight.
enum class Outcome { InFlight, Orbit, OutOfFuel, Crashed, Aborted };

// Temporary and permanent effects caused by random events.
struct FlightModifiers {
    double thrustCap = 1.0;             // permanent throttle limit (engine fault)
    double tempThrustMultiplier = 1.0;  // temporary throttle change
    int thrustTicksLeft = 0;
    double dragMultiplier = 1.0;        // temporary extra drag (bad weather)
    int dragTicksLeft = 0;
    double burnMultiplier = 1.0;        // temporary fuel-saving (tailwind)
    int burnTicksLeft = 0;
    double leakRateKgS = 0.0;           // continuous fuel leak
    bool payloadDamaged = false;        // solar flare damage halves the payload reward
};

// Everything that changes during a flight.
struct FlightState {
    int timeSec = 0;
    double altitudeM = 0.0;
    double velocityXMs = 0.0;  // horizontal speed
    double velocityYMs = 0.0;  // vertical speed (positive = up)
    double fuelKg = 0.0;
    double massKg = 0.0;
    double pitchDeg = VERTICAL_PITCH_DEG;
    double throttle = 0.0;     // 0..1 actually applied this tick
    double dynamicPressurePa = 0.0;
    double gravityMs2 = G0;
    double maxAltitudeM = 0.0;
    double maxSpeedMs = 0.0;
    bool liftedOff = false;
    bool passedMaxQ = false;
    int decisionPoints = 0;
    int eventsTriggered = 0;
    int lastEventTime = 0;
    FlightModifiers mods;
    Outcome outcome = Outcome::InFlight;
    std::string endReason;
    std::string lastMessage;
};

FlightState createInitialState(const LaunchConfig& config);   // rocket fuelled on the pad
double gravityAt(double altitudeM);                            // inverse-square gravity
double airDensityAt(double altitudeM);                         // exponential atmosphere
double pitchForAltitude(int launchAngleDeg, double altitudeM); // simple gravity-turn program
double speedOf(const FlightState& state);                      // total speed |v|
void stepPhysics(FlightState& state, const LaunchConfig& config); // advance one tick
void updateMilestone(FlightState& state, double prevAltitude, double prevPressure,
                     double prevFuel);                         // set the status message
void updateOutcome(FlightState& state);                        // detect the end of the flight
void endFlight(FlightState& state, Outcome outcome, const std::string& reason);
const char* outcomeTitle(Outcome outcome);  // "ORBIT REACHED", ...
const char* outcomeCode(Outcome outcome);   // "ORBIT", "OUT_OF_FUEL", ... (saved to file)
double fuelPercentLeft(const FlightState& state, const Rocket& rocket);

#endif
