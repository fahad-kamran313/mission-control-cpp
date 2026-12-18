// score.h - Mission score calculation.
#ifndef SCORE_H
#define SCORE_H

#include "physics.h"
#include "rocket.h"

// Every part of the score, so the ending screen can explain it.
struct ScoreBreakdown {
    int altitudePoints = 0;
    int fuelPoints = 0;
    int payloadPoints = 0;
    int orbitBonus = 0;
    int decisionPoints = 0;
    int costPenalty = 0;
    double multiplier = 1.0;
    int total = 0;
};

// Scoring rules (all in one place so they are easy to tweak).
constexpr double ALTITUDE_POINTS_PER_KM = 4.0;     // up to the orbit altitude
constexpr double FUEL_POINTS_PER_PERCENT = 20.0;   // only when orbit is reached
constexpr int ORBIT_BONUS_POINTS = 1000;
constexpr double COST_PENALTY_PER_MILLION = 2.0;
constexpr double CRASH_ALTITUDE_FACTOR = 0.25;     // a crash keeps only 25% of altitude points
constexpr double ABORT_ALTITUDE_FACTOR = 0.5;      // a safe abort keeps 50%
constexpr double DAMAGED_PAYLOAD_FACTOR = 0.5;     // solar-flare damage halves the reward

// Work out the full score for a finished flight.
ScoreBreakdown calculateScore(const FlightState& state, const LaunchConfig& config);

#endif
