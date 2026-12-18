// ui.h - Everything the player sees: boxes, menus, the live flight frame and ending screens.
#ifndef UI_H
#define UI_H

#include <cstddef>
#include <string>
#include <vector>

#include "physics.h"
#include "rocket.h"
#include "score.h"
#include "storage.h"
#include "utils.h"

// One line of text inside a box, with its colour.
struct BoxLine {
    std::string text;
    const char* color;
};

// Description of a random event shown to the player.
struct EventCard {
    std::string title;
    const char* color;
    std::vector<std::string> lines;    // what happened
    std::vector<std::string> options;  // the choices (2 or 3)
};

constexpr std::size_t MENU_WIDTH = 64;  // inner width of normal boxes

// ---------- General ----------
void showTitleBanner();                                        // big ASCII logo
void drawBox(const std::string& title, const std::vector<BoxLine>& lines, const char* borderColor,
             std::size_t width);                               // framed box of text
int showMenu(const std::string& title, const std::vector<std::string>& options); // returns 1..n
void showMessage(const std::string& message, const char* color); // single coloured line

// ---------- Launch setup ----------
void showDifficultyTable();
void showRocketTable();
void showPayloadTable();
void showParameterHelp();
void showLaunchSummary(const LaunchConfig& config);
void showCountdown(bool fastMode);

// ---------- Flight ----------
void renderFlightFrame(const FlightState& state, const LaunchConfig& config); // redraw in place
int showEventCard(const EventCard& card, const FlightState& state, const LaunchConfig& config);
void showEventResult(const std::string& message, const char* color);

// ---------- After the flight ----------
void showEnding(const FlightState& state, const LaunchConfig& config, const ScoreBreakdown& score);
void showMissionLog(const LoadResult& data);
void showLeaderboard(const LoadResult& data);
void showHowToPlay();
void showGoodbye();

#endif
