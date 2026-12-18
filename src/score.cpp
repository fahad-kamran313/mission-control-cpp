// score.cpp - Turns a finished flight into points.
#include "score.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr double METERS_PER_KM = 1000.0;

// Fraction of altitude points kept for each outcome.
double altitudeFactor(Outcome outcome) {
    switch (outcome) {
        case Outcome::Crashed: return CRASH_ALTITUDE_FACTOR;
        case Outcome::Aborted: return ABORT_ALTITUDE_FACTOR;
        case Outcome::Orbit:
        case Outcome::OutOfFuel:
        case Outcome::InFlight: break;
    }
    return 1.0;
}

// Points for the highest altitude reached (capped at the orbit altitude).
int altitudePoints(const FlightState& state) {
    const double km = std::min(state.maxAltitudeM, ORBIT_ALTITUDE_M) / METERS_PER_KM;
    return static_cast<int>(std::lround(km * ALTITUDE_POINTS_PER_KM * altitudeFactor(state.outcome)));
}
}  // namespace

// total = (altitude + fuel + payload + orbit bonus + decisions - cost) * difficulty multiplier
ScoreBreakdown calculateScore(const FlightState& state, const LaunchConfig& config) {
    ScoreBreakdown score;
    score.altitudePoints = altitudePoints(state);
    if (state.outcome == Outcome::Orbit) {
        score.fuelPoints = static_cast<int>(
            std::lround(fuelPercentLeft(state, config.rocket) * FUEL_POINTS_PER_PERCENT));
        const double payloadFactor = state.mods.payloadDamaged ? DAMAGED_PAYLOAD_FACTOR : 1.0;
        score.payloadPoints = static_cast<int>(std::lround(config.payload.rewardPoints * payloadFactor));
        score.orbitBonus = ORBIT_BONUS_POINTS;
    }
    score.decisionPoints = state.decisionPoints;
    score.costPenalty = static_cast<int>(std::lround(config.rocket.costMillions * COST_PENALTY_PER_MILLION));
    score.multiplier = config.difficulty.scoreMultiplier;

    const int base = score.altitudePoints + score.fuelPoints + score.payloadPoints + score.orbitBonus +
                     score.decisionPoints - score.costPenalty;
    score.total = std::max(0, static_cast<int>(std::lround(base * score.multiplier)));
    return score;
}
