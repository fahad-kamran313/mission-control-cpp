// rocket.h - Rocket, payload and difficulty data plus the launch configuration.
#ifndef ROCKET_H
#define ROCKET_H

#include <string>

// A launch vehicle. All values in SI units (kg, newtons, seconds).
struct Rocket {
    std::string name;
    std::string description;
    double dryMassKg;       // empty rocket mass
    double maxThrustN;      // engine thrust at 100% throttle
    double fuelCapacityKg;  // maximum propellant load
    double burnRateKgS;     // fuel used per second at 100% throttle
    double dragAreaM2;      // drag coefficient * frontal area (Cd * A)
    int costMillions;       // price of one launch in $ million
};

// Something we want to put into orbit.
struct Payload {
    std::string name;
    std::string description;
    double massKg;
    int rewardPoints;  // points earned if the payload reaches orbit
};

enum class Difficulty { Easy, Normal, Hard };

// Settings that change with the chosen difficulty level.
struct DifficultySettings {
    Difficulty level;
    std::string name;
    double eventChancePerSecond;  // chance that a random event starts on a given tick
    double burnMultiplier;        // > 1 means engines are thirstier
    double riskMultiplier;        // scales the failure chance of risky choices
    int maxEvents;                // maximum events in one flight
    double scoreMultiplier;       // final score multiplier
};

// Everything the flight director chose before launch.
struct LaunchConfig {
    std::string directorName;
    Rocket rocket;
    Payload payload;
    DifficultySettings difficulty;
    int fuelPercent;     // how full the tanks are (10..100)
    int thrustPercent;   // planned throttle (50..100)
    int launchAngleDeg;  // pitch after clearing the tower (45..90, 90 = straight up)
};

// Table sizes and input limits.
constexpr int ROCKET_COUNT = 3;
constexpr int PAYLOAD_COUNT = 4;
constexpr int DIFFICULTY_COUNT = 3;
constexpr int MIN_FUEL_PERCENT = 10;
constexpr int MAX_FUEL_PERCENT = 100;
constexpr int MIN_THRUST_PERCENT = 50;
constexpr int MAX_THRUST_PERCENT = 100;
constexpr int MIN_LAUNCH_ANGLE = 45;
constexpr int MAX_LAUNCH_ANGLE = 90;
constexpr double PERCENT = 100.0;

const Rocket& getRocket(int index);                     // 0-based, out-of-range returns the first
const Payload& getPayload(int index);                   // 0-based, out-of-range returns the first
const DifficultySettings& getDifficulty(int index);     // 0-based, out-of-range returns Normal
double startingFuelKg(const Rocket& rocket, int fuelPercent);  // fuel actually loaded
double liftoffThrustToWeight(const Rocket& rocket, const Payload& payload, int fuelPercent,
                             int thrustPercent);         // > 1.0 means the rocket can lift off

#endif
