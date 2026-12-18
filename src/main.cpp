// main.cpp - Entry point, main menu, launch setup and live simulation loop.
#include <cmath>
#include <cstdlib>
#include <random>
#include <string>

#include "events.h"
#include "physics.h"
#include "rocket.h"
#include "score.h"
#include "storage.h"
#include "ui.h"
#include "utils.h"

namespace {
constexpr std::size_t MAX_NAME_LENGTH = 12;
constexpr int TICK_DELAY_MS = 50;
constexpr int END_PAUSE_MS = 900;
constexpr double METERS_PER_KM = 1000.0;

// Menu choice constants.
constexpr int MENU_NEW_LAUNCH = 1;
constexpr int MENU_MISSION_LOG = 2;
constexpr int MENU_LEADERBOARD = 3;
constexpr int MENU_HOW_TO_PLAY = 4;
constexpr int MENU_EXIT = 5;

constexpr int CONFIRM_LAUNCH = 1;
constexpr int CONFIRM_RECONFIGURE = 2;
constexpr int CONFIRM_CANCEL = 3;

// Command-line settings (optional --fast and --seed <N> for repeatable testing).
struct AppOptions {
    bool fastMode = false;
    unsigned int seed = 0;
    bool hasCustomSeed = false;
};

// Parse optional command-line flags.
AppOptions parseArgs(int argc, char* argv[]) {
    AppOptions options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        int parsedSeed = 0;
        if (arg == "--fast") {
            options.fastMode = true;
        } else if (arg == "--seed" && i + 1 < argc && parseInt(argv[i + 1], parsedSeed)) {
            options.seed = static_cast<unsigned int>(parsedSeed);
            options.hasCustomSeed = true;
            ++i;
        }
    }
    return options;
}

// Ask the player for fuel load, throttle percentage and launch angle.
void promptFlightParameters(LaunchConfig& config) {
    clearScreen();
    showParameterHelp();
    config.fuelPercent = readInt("Fuel load (%)", MIN_FUEL_PERCENT, MAX_FUEL_PERCENT);
    config.thrustPercent = readInt("Thrust setting (%)", MIN_THRUST_PERCENT, MAX_THRUST_PERCENT);
    config.launchAngleDeg = readInt("Launch angle (deg)", MIN_LAUNCH_ANGLE, MAX_LAUNCH_ANGLE);
}

// Walk the player through vehicle selection and launch parameters; false if cancelled.
bool configureLaunch(LaunchConfig& config) {
    clearScreen();
    showTitleBanner();
    config.directorName = readName("Flight Director callsign", MAX_NAME_LENGTH);

    clearScreen();
    showDifficultyTable();
    config.difficulty = getDifficulty(readInt("Choose difficulty", 1, DIFFICULTY_COUNT) - 1);

    clearScreen();
    showRocketTable();
    config.rocket = getRocket(readInt("Choose rocket", 1, ROCKET_COUNT) - 1);

    clearScreen();
    showPayloadTable();
    config.payload = getPayload(readInt("Choose payload", 1, PAYLOAD_COUNT) - 1);

    while (true) {
        promptFlightParameters(config);
        clearScreen();
        showLaunchSummary(config);
        const int action = showMenu("CONFIRM LAUNCH",
                                    {"Proceed to countdown & launch",
                                     "Re-enter flight parameters",
                                     "Cancel and return to main menu"});
        if (action == CONFIRM_LAUNCH) return true;
        if (action == CONFIRM_CANCEL) return false;
    }
}

// Run the live physics + event loop from T+00:00 until an outcome is reached.
FlightState flyMission(const LaunchConfig& config, const AppOptions& options, Random& rng) {
    showCountdown(options.fastMode);
    clearScreen();
    hideCursor();

    FlightState state = createInitialState(config);
    renderFlightFrame(state, config);

    while (state.outcome == Outcome::InFlight) {
        const double prevAlt = state.altitudeM;
        const double prevPressure = state.dynamicPressurePa;
        const double prevFuel = state.fuelKg;

        stepPhysics(state, config);
        updateMilestone(state, prevAlt, prevPressure, prevFuel);
        updateOutcome(state);

        if (maybeTriggerEvent(state, config, rng)) {
            clearScreen();
            hideCursor();
        }
        if (!options.fastMode || state.outcome != Outcome::InFlight) {
            renderFlightFrame(state, config);
        }
        sleepMs(options.fastMode ? 0 : TICK_DELAY_MS);
    }

    showCursor();
    sleepMs(options.fastMode ? 0 : END_PAUSE_MS);
    return state;
}

// Build a CSV record from the completed flight and write it to disk.
void recordCompletedMission(const FlightState& state, const LaunchConfig& config,
                            const ScoreBreakdown& score) {
    MissionRecord record;
    record.date = currentDateTime();
    record.director = config.directorName;
    record.difficulty = config.difficulty.name;
    record.rocket = config.rocket.name;
    record.payload = config.payload.name;
    record.outcome = outcomeCode(state.outcome);
    record.maxAltitudeKm = state.maxAltitudeM / METERS_PER_KM;
    record.maxSpeedMs = state.maxSpeedMs;
    record.fuelLeftPercent = static_cast<int>(std::lround(fuelPercentLeft(state, config.rocket)));
    record.flightTimeSec = state.timeSec;
    record.score = score.total;

    if (saveMission(record)) {
        showMessage("  Mission saved to " + std::string(MISSIONS_FILE) + ".", Color::GREEN);
    } else {
        showMessage("  Warning: could not save mission to " + std::string(MISSIONS_FILE) + ".", Color::RED);
    }
}

// Execute a complete mission from configuration to debriefing.
void startNewLaunch(const AppOptions& options, Random& rng) {
    LaunchConfig config{};
    if (!configureLaunch(config)) {
        return;
    }
    const FlightState finalState = flyMission(config, options, rng);
    const ScoreBreakdown score = calculateScore(finalState, config);
    showEnding(finalState, config, score);
    recordCompletedMission(finalState, config, score);
    waitForEnter();
}

// Display one of the secondary screens and wait for Enter.
void showScreenAndPause(int choice) {
    clearScreen();
    if (choice == MENU_MISSION_LOG) {
        showMissionLog(loadMissions());
    } else if (choice == MENU_LEADERBOARD) {
        showLeaderboard(loadMissions());
    } else if (choice == MENU_HOW_TO_PLAY) {
        showHowToPlay();
    }
    waitForEnter();
}
}  // namespace

int main(int argc, char* argv[]) {
    enableAnsiTerminal();
    std::atexit(restoreTerminal);

    const AppOptions options = parseArgs(argc, argv);
    const unsigned int seed = options.hasCustomSeed ? options.seed : std::random_device{}();
    Random rng(seed);

    while (true) {
        clearScreen();
        showTitleBanner();
        const int choice = showMenu("MAIN MENU",
                                    {"New Launch",
                                     "Mission Log",
                                     "Leaderboard",
                                     "How to Play",
                                     "Exit"});
        if (choice == MENU_NEW_LAUNCH) {
            startNewLaunch(options, rng);
        } else if (choice == MENU_EXIT) {
            clearScreen();
            showGoodbye();
            return 0;
        } else {
            showScreenAndPause(choice);
        }
    }
}
