// rocket.cpp - Constant tables of rockets, payloads and difficulty levels.
#include "rocket.h"

#include "physics.h"

namespace {
// Rockets: name, description, dry mass, max thrust, fuel capacity, burn rate, Cd*A, cost.
const Rocket ROCKETS[ROCKET_COUNT] = {
    {"Sparrow I", "Small and cheap. Light payloads only.", 3000.0, 360000.0, 18000.0, 110.0, 1.1, 25},
    {"Falcon-X", "Reliable workhorse. Balanced design.", 9000.0, 1150000.0, 60000.0, 360.0, 2.8, 60},
    {"Titan Heavy", "Huge and expensive. Lifts anything.", 24000.0, 3300000.0, 170000.0, 1030.0, 6.0, 140},
};

// Payloads: name, description, mass, reward points.
const Payload PAYLOADS[PAYLOAD_COUNT] = {
    {"Weather Sat", "Small weather-watching satellite.", 600.0, 400},
    {"GPS Sat", "Navigation satellite for the GPS network.", 1800.0, 800},
    {"Telescope", "Deep-space telescope. Fragile and valuable.", 3500.0, 1200},
    {"Crew Capsule", "Three astronauts. The ultimate test.", 6500.0, 1800},
};

// Difficulties: level, name, event chance/s, burn multiplier, risk, max events, score multiplier.
const DifficultySettings DIFFICULTIES[DIFFICULTY_COUNT] = {
    {Difficulty::Easy, "EASY", 0.015, 0.92, 0.7, 2, 1.0},
    {Difficulty::Normal, "NORMAL", 0.025, 1.00, 1.0, 3, 1.5},
    {Difficulty::Hard, "HARD", 0.040, 1.08, 1.4, 5, 2.0},
};

constexpr int NORMAL_DIFFICULTY_INDEX = 1;
}  // namespace

// Look up a rocket by index; invalid indexes fall back to the first rocket (no out-of-bounds read).
const Rocket& getRocket(int index) {
    return (index >= 0 && index < ROCKET_COUNT) ? ROCKETS[index] : ROCKETS[0];
}

// Look up a payload by index; invalid indexes fall back to the first payload.
const Payload& getPayload(int index) {
    return (index >= 0 && index < PAYLOAD_COUNT) ? PAYLOADS[index] : PAYLOADS[0];
}

// Look up difficulty settings by index; invalid indexes fall back to Normal.
const DifficultySettings& getDifficulty(int index) {
    return (index >= 0 && index < DIFFICULTY_COUNT) ? DIFFICULTIES[index]
                                                    : DIFFICULTIES[NORMAL_DIFFICULTY_INDEX];
}

// Fuel loaded = capacity * fuel% / 100.
double startingFuelKg(const Rocket& rocket, int fuelPercent) {
    return rocket.fuelCapacityKg * fuelPercent / PERCENT;
}

// Thrust-to-weight ratio on the pad: TWR = thrust / (mass * g0).
double liftoffThrustToWeight(const Rocket& rocket, const Payload& payload, int fuelPercent,
                             int thrustPercent) {
    const double mass = rocket.dryMassKg + payload.massKg + startingFuelKg(rocket, fuelPercent);
    const double thrust = rocket.maxThrustN * thrustPercent / PERCENT;
    return thrust / (mass * G0);
}
