// ui.cpp - Drawing code. Only this file decides how things look on screen.
#include "ui.h"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace {
// ---------- Layout constants ----------
constexpr std::size_t FRAME_INNER = 78;                               // flight frame inner width
constexpr std::size_t SKY_WIDTH = 30;                                 // left animation column
constexpr std::size_t PANEL_WIDTH = FRAME_INNER - SKY_WIDTH - 1;      // right telemetry column
constexpr std::size_t LABEL_WIDTH = 13;
constexpr std::size_t TABLE_WIDTH = 96;                               // mission log width
constexpr std::size_t BOARD_WIDTH = 84;                               // leaderboard width
constexpr int SKY_ROWS = 16;
constexpr int SPRITE_ROWS = 4;
constexpr int FLAME_ROWS = 2;
constexpr int FLAME_FRAME_COUNT = 2;
constexpr int SPRITE_WIDTH = 4;
constexpr int ROCKET_LOW_ROW = SKY_ROWS - 1 - FLAME_ROWS - SPRITE_ROWS;  // sits on the pad
constexpr int ROCKET_HIGH_ROW = 2;                                       // highest drawn row
constexpr int ROCKET_COLUMN = 13;
constexpr int TOWER_HEIGHT = 5;
constexpr int TOWER_OFFSET = 6;
constexpr int PAD_HALF_WIDTH = 3;

// ---------- Animation constants ----------
constexpr double GROUND_SCROLL_M_PER_ROW = 40.0;  // ground drops one row every 40 m climbed
constexpr double SKY_SCROLL_M_PER_ROW = 250.0;    // clouds / stars drift one row every 250 m
constexpr double CLOUD_LAYER_TOP_M = 12000.0;
constexpr double SPACE_START_M = 60000.0;
constexpr unsigned int HASH_ROW = 73856093u;
constexpr unsigned int HASH_COL = 19349663u;
constexpr unsigned int HASH_MIX = 0x5bd1e995u;
constexpr unsigned int CLOUD_DENSITY = 23;   // 1 in N cells is a cloud
constexpr unsigned int HAZE_DENSITY = 41;
constexpr unsigned int STAR_DENSITY = 17;
constexpr unsigned int BRIGHT_STAR_DENSITY = 61;
constexpr int ROW_OFFSET = 1000000;          // keeps the hashed row number positive
constexpr int COUNTDOWN_START = 3;
constexpr int COUNTDOWN_STEP_MS = 700;

// ---------- Display thresholds ----------
constexpr int BIG_BAR = 20;
constexpr int SMALL_BAR = 12;
constexpr double METERS_PER_KM = 1000.0;
constexpr double PA_PER_KPA = 1000.0;
constexpr double KN_PER_N = 0.001;
constexpr double FUEL_GOOD = 0.5;
constexpr double FUEL_LOW = 0.2;
constexpr double STRESS_WARN = 0.5;
constexpr double STRESS_DANGER = 0.8;
constexpr double TWR_SAFE = 1.2;
constexpr int SECONDS_PER_MINUTE = 60;

const char* const ROCKET_SPRITE[SPRITE_ROWS] = {" /\\ ", "|  |", "|[]|", "/||\\"};
const char* const FLAME_FRAMES[FLAME_FRAME_COUNT][FLAME_ROWS] = {{"\\**/", " ** "}, {"\\##/", " '' "}};
const std::string EOL = "\x1b[K\n";  // clear the rest of the line, then newline

// Characters and colour tags of the animated sky column.
struct SkyGrid {
    std::vector<std::string> chars;
    std::vector<std::string> tags;
};

// "mm:ss" mission clock.
std::string formatClock(int seconds) {
    const int minutes = seconds / SECONDS_PER_MINUTE;
    const int rest = seconds % SECONDS_PER_MINUTE;
    return (minutes < 10 ? "0" : "") + std::to_string(minutes) + ":" + (rest < 10 ? "0" : "") +
           std::to_string(rest);
}

// Wrap a plain string in a colour.
std::string paint(const std::string& text, const char* color) {
    return std::string(color) + text + Color::RESET;
}

// "+==[ TITLE ]=====+" border of the requested inner width.
std::string titledBorder(const std::string& title, std::size_t width) {
    const std::string label = title.empty() ? "" : "[ " + title + " ]";
    const std::size_t leftFill = title.empty() ? 0 : 2;
    const std::size_t used = std::min(width, leftFill + label.size());
    return "+" + std::string(leftFill, '=') + label.substr(0, width - leftFill) +
           std::string(width - used, '=') + "+";
}

// Colour used for an outcome code read from the file.
const char* outcomeColor(const std::string& code) {
    if (code == "ORBIT") return Color::GREEN;
    if (code == "CRASHED") return Color::RED;
    if (code == "OUT_OF_FUEL") return Color::YELLOW;
    return Color::MAGENTA;
}

// Colour for each outcome enum value.
const char* outcomeColor(Outcome outcome) {
    return outcomeColor(std::string(outcomeCode(outcome)));
}

// Readable label for an outcome code ("OUT_OF_FUEL" -> "OUT OF FUEL").
std::string outcomeLabel(const std::string& code) {
    std::string label = code;
    std::replace(label.begin(), label.end(), '_', ' ');
    return label;
}

// Green when plenty, yellow when getting low, red when critical.
const char* levelColor(double fraction, double good, double low) {
    if (fraction >= good) return Color::GREEN;
    if (fraction >= low) return Color::YELLOW;
    return Color::RED;
}

// Green when safe, yellow when stressed, red when close to failure.
const char* stressColor(double fraction) {
    if (fraction >= STRESS_DANGER) return Color::RED;
    if (fraction >= STRESS_WARN) return Color::YELLOW;
    return Color::GREEN;
}

// ================================================================ sky animation

// A blank sky grid.
SkyGrid makeEmptySky() {
    return SkyGrid{std::vector<std::string>(SKY_ROWS, std::string(SKY_WIDTH, ' ')),
                   std::vector<std::string>(SKY_ROWS, std::string(SKY_WIDTH, ' '))};
}

// Set one cell if it is inside the grid.
void putCell(SkyGrid& grid, int row, int col, char c, char tag) {
    if (row < 0 || row >= SKY_ROWS || col < 0 || col >= static_cast<int>(SKY_WIDTH)) {
        return;
    }
    grid.chars[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] = c;
    grid.tags[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] = tag;
}

// Write a short string starting at (row, col).
void putText(SkyGrid& grid, int row, int col, const std::string& text, char tag) {
    for (std::size_t i = 0; i < text.size(); ++i) {
        putCell(grid, row, col + static_cast<int>(i), text[i], tag);
    }
}

// Pseudo-random but repeatable value for a sky cell, so clouds/stars scroll smoothly.
unsigned int cellHash(int worldRow, int col) {
    unsigned int hash = static_cast<unsigned int>(worldRow + ROW_OFFSET) * HASH_ROW;
    hash ^= static_cast<unsigned int>(col) * HASH_COL;
    hash ^= hash >> 13;
    hash *= HASH_MIX;
    return hash ^ (hash >> 15);
}

// Clouds low down, haze higher up, stars in space; everything drifts down as we climb.
void drawBackground(SkyGrid& grid, double altitudeM) {
    const int scroll = static_cast<int>(altitudeM / SKY_SCROLL_M_PER_ROW);
    for (int row = 0; row < SKY_ROWS; ++row) {
        for (int col = 0; col < static_cast<int>(SKY_WIDTH); ++col) {
            const unsigned int hash = cellHash(row - scroll, col);
            if (altitudeM < CLOUD_LAYER_TOP_M) {
                if (hash % CLOUD_DENSITY == 0) putCell(grid, row, col, '~', 'c');
            } else if (altitudeM < SPACE_START_M) {
                if (hash % HAZE_DENSITY == 0) putCell(grid, row, col, '.', 's');
            } else if (hash % BRIGHT_STAR_DENSITY == 0) {
                putCell(grid, row, col, '*', 'S');
            } else if (hash % STAR_DENSITY == 0) {
                putCell(grid, row, col, '.', 's');
            }
        }
    }
}

// Ground, launch pad and tower; they slide down out of view as the rocket climbs.
void drawGround(SkyGrid& grid, double altitudeM) {
    const int groundRow = SKY_ROWS - 1 + static_cast<int>(altitudeM / GROUND_SCROLL_M_PER_ROW);
    if (groundRow >= SKY_ROWS) {
        return;
    }
    putText(grid, groundRow, 0, std::string(SKY_WIDTH, '^'), 'g');
    putText(grid, groundRow, ROCKET_COLUMN - PAD_HALF_WIDTH,
            std::string(SPRITE_WIDTH + 2 * PAD_HALF_WIDTH, '='), 'p');
    for (int i = 1; i <= TOWER_HEIGHT; ++i) {
        putCell(grid, groundRow - i, ROCKET_COLUMN + TOWER_OFFSET, '#', 'p');
    }
}

// Screen row of the rocket's nose: rises with the square root of altitude.
int rocketTopRow(double altitudeM) {
    const double fraction = std::sqrt(std::min(1.0, std::max(0.0, altitudeM) / ORBIT_ALTITUDE_M));
    return ROCKET_LOW_ROW - static_cast<int>(std::lround(fraction * (ROCKET_LOW_ROW - ROCKET_HIGH_ROW)));
}

// Rocket sprite plus a flickering flame while the engine is burning.
void drawRocket(SkyGrid& grid, const FlightState& state) {
    const int top = rocketTopRow(state.altitudeM);
    for (int i = 0; i < SPRITE_ROWS; ++i) {
        putText(grid, top + i, ROCKET_COLUMN, ROCKET_SPRITE[i], 'r');
    }
    if (state.throttle <= 0.0) {
        return;
    }
    const int frame = state.timeSec % FLAME_FRAME_COUNT;
    putText(grid, top + SPRITE_ROWS, ROCKET_COLUMN, FLAME_FRAMES[frame][0], 'f');
    putText(grid, top + SPRITE_ROWS + 1, ROCKET_COLUMN, FLAME_FRAMES[frame][1], 'F');
}

// Map a cell tag to its colour.
const char* tagColor(char tag) {
    switch (tag) {
        case 'r': return Color::WHITE;
        case 'f': return Color::YELLOW;
        case 'F': return Color::RED;
        case 'g': return Color::GREEN;
        case 'p': return Color::GRAY;
        case 'c': return Color::WHITE;
        case 's': return Color::GRAY;
        case 'S': return Color::WHITE;
        default: return Color::RESET;
    }
}

// Turn one grid row into text, only emitting a colour code when the colour changes.
std::string renderSkyRow(const SkyGrid& grid, int row) {
    const std::string& chars = grid.chars[static_cast<std::size_t>(row)];
    const std::string& tags = grid.tags[static_cast<std::size_t>(row)];
    std::string out;
    char currentTag = '\0';
    for (std::size_t col = 0; col < SKY_WIDTH; ++col) {
        if (tags[col] != currentTag) {
            currentTag = tags[col];
            out += tagColor(currentTag);
        }
        out += chars[col];
    }
    return out + Color::RESET;
}

// ================================================================ telemetry panel

// " LABEL        value" padded to exactly PANEL_WIDTH visible characters.
std::string panelField(const std::string& label, const std::string& value, const char* color) {
    return std::string(Color::GRAY) + " " + padRight(label, LABEL_WIDTH) + color +
           padRight(value, PANEL_WIDTH - 1 - LABEL_WIDTH) + Color::RESET;
}

// A blank telemetry row.
std::string panelBlank() {
    return std::string(PANEL_WIDTH, ' ');
}

// Flight phase plus warnings about active event effects.
std::string statusText(const FlightState& state) {
    std::string text = !state.liftedOff ? "ON PAD" : (state.throttle > 0.0 ? "POWERED ASCENT" : "COASTING");
    if (state.mods.thrustCap < 1.0) text += " | ENG LIMIT";
    if (state.mods.leakRateKgS > 0.0) text += " | LEAK";
    if (state.mods.payloadDamaged) text += " | PAYLOAD DMG";
    return text;
}

// Rows about position and speed.
void addMotionRows(std::vector<std::string>& rows, const FlightState& s) {
    const double altFraction = s.altitudeM / ORBIT_ALTITUDE_M;
    const double speedFraction = s.velocityXMs / ORBIT_VELOCITY_MS;
    const std::string sign = s.velocityYMs >= 0.0 ? "+" : "";
    rows.push_back(panelBlank());
    rows.push_back(panelField("ALTITUDE", formatDecimal(s.altitudeM / METERS_PER_KM, 2) + " km", Color::WHITE));
    rows.push_back(panelField("TO ORBIT", makeBar(altFraction, BIG_BAR) + " " +
                              std::to_string(static_cast<int>(std::min(1.0, altFraction) * PERCENT)) + "%", Color::CYAN));
    rows.push_back(panelBlank());
    rows.push_back(panelField("SPEED", formatWithCommas(std::lround(speedOf(s))) + " m/s", Color::WHITE));
    rows.push_back(panelField("HORIZONTAL", padRight(formatWithCommas(std::lround(s.velocityXMs)) + " m/s", 11) +
                              makeBar(speedFraction, SMALL_BAR), Color::CYAN));
    rows.push_back(panelField("VERTICAL", sign + formatWithCommas(std::lround(s.velocityYMs)) + " m/s", Color::WHITE));
    rows.push_back(panelBlank());
}

// Rows about the vehicle itself.
void addVehicleRows(std::vector<std::string>& rows, const FlightState& s, const LaunchConfig& c) {
    const double fuelFraction = s.fuelKg / c.rocket.fuelCapacityKg;
    const double stress = s.dynamicPressurePa / MAX_DYNAMIC_PRESSURE_PA;
    rows.push_back(panelField("FUEL", makeBar(fuelFraction, BIG_BAR) + " " +
                              formatDecimal(fuelFraction * PERCENT, 0) + "%", levelColor(fuelFraction, FUEL_GOOD, FUEL_LOW)));
    rows.push_back(panelField("THROTTLE", formatDecimal(s.throttle * PERCENT, 0) + "%", Color::WHITE));
    rows.push_back(panelField("PITCH", formatDecimal(s.pitchDeg, 0) + " deg", Color::WHITE));
    rows.push_back(panelField("AIR STRESS", padRight(formatDecimal(s.dynamicPressurePa / PA_PER_KPA, 1) + " kPa", 11) +
                              makeBar(stress, SMALL_BAR), stressColor(stress)));
    rows.push_back(panelField("GRAVITY", formatDecimal(s.gravityMs2, 2) + " m/s2", Color::WHITE));
    rows.push_back(panelField("MASS", formatWithCommas(std::lround(s.massKg)) + " kg", Color::WHITE));
    rows.push_back(panelBlank());
    rows.push_back(panelField("STATUS", statusText(s), Color::YELLOW));
}

// All telemetry rows, exactly SKY_ROWS long.
std::vector<std::string> buildPanel(const FlightState& state, const LaunchConfig& config) {
    std::vector<std::string> rows;
    rows.reserve(SKY_ROWS);
    addMotionRows(rows, state);
    addVehicleRows(rows, state, config);
    rows.resize(SKY_ROWS, panelBlank());
    return rows;
}

// Top line of the flight frame: names on the left, difficulty and clock on the right.
std::string headerLine(const FlightState& state, const LaunchConfig& config) {
    const std::string left = " MISSION CONTROL :: " + config.rocket.name + " + " + config.payload.name;
    const std::string right = config.difficulty.name + "   T+" + formatClock(state.timeSec) + " ";
    return std::string(Color::BOLD) + Color::CYAN + padRight(left, FRAME_INNER - right.size()) + right +
           Color::RESET;
}

// Horizontal frame borders.
std::string fullBorder() {
    return paint("+" + std::string(FRAME_INNER, '=') + "+", Color::BLUE);
}

std::string splitBorder() {
    return paint("+" + std::string(SKY_WIDTH, '=') + "+" + std::string(PANEL_WIDTH, '=') + "+", Color::BLUE);
}

// ================================================================ ending screens

// Draw the ASCII art that belongs to an outcome.
void printEndingArt(Outcome outcome) {
    static const std::vector<std::string> orbitArt = {
        R"(        *          .             *            .        )",
        R"(   .         _.-------._     ===[#]===    *            )",
        R"(        *  .'  .   .    '.       |               .     )",
        R"(          /   .  EARTH .  \                *           )",
        R"(   *     |  .    .     .   |   .                       )",
        R"(          \    .    .     /         *          .       )",
        R"(      .    '._  .    .  _.'                            )",
        R"(              '-------'          .        *            )"};
    static const std::vector<std::string> fuelArt = {
        R"(                .-""""""""""-.                 )",
        R"(              .'  E        F  '.               )",
        R"(             /   \   .  .  .    \              )",
        R"(            |     \              |             )",
        R"(            |      \             |             )",
        R"(             \      O           /              )",
        R"(              '.              .'               )",
        R"(                '-..........-'                 )",
        R"(            ~ the tanks ran dry ~              )"};
    static const std::vector<std::string> crashArt = {
        R"(                 \    |    /                   )",
        R"(             '.   \   |   /   .'               )",
        R"(           --   *  B O O M  *   --             )",
        R"(             .'   /   |   \   '.               )",
        R"(                 /    |    \                   )",
        R"(          ___/\____/\___/\____/\___            )",
        R"(         //////////////////////////            )"};
    static const std::vector<std::string> abortArt = {
        R"(                   _.---._                     )",
        R"(                 .'       '.                   )",
        R"(                /   ABORT   \                  )",
        R"(               '-.-.-.-.-.-.-'                 )",
        R"(                 \ \  |  / /                   )",
        R"(                  \ \ | / /                    )",
        R"(                   [=====]                     )",
        R"(                   | CAP |                     )",
        R"(                   '-----'                     )",
        R"(         escape system fired - crew safe       )"};
    const std::vector<std::string>* art = &abortArt;
    if (outcome == Outcome::Orbit) art = &orbitArt;
    if (outcome == Outcome::OutOfFuel) art = &fuelArt;
    if (outcome == Outcome::Crashed) art = &crashArt;
    for (const std::string& line : *art) {
        std::cout << outcomeColor(outcome) << line << Color::RESET << '\n';
    }
}

// Flight statistics box.
void showFlightStats(const FlightState& s, const LaunchConfig& c) {
    drawBox("FLIGHT REPORT", {
        {"Reason      : " + s.endReason, outcomeColor(s.outcome)},
        {"Director    : " + c.directorName + "   (" + c.difficulty.name + ")", Color::WHITE},
        {"Vehicle     : " + c.rocket.name + " carrying " + c.payload.name, Color::WHITE},
        {"Max altitude: " + formatDecimal(s.maxAltitudeM / METERS_PER_KM, 1) + " km", Color::WHITE},
        {"Max speed   : " + formatWithCommas(std::lround(s.maxSpeedMs)) + " m/s", Color::WHITE},
        {"Fuel left   : " + formatDecimal(fuelPercentLeft(s, c.rocket), 1) + " %", Color::WHITE},
        {"Flight time : T+" + formatClock(s.timeSec) + "   Events handled: " + std::to_string(s.eventsTriggered), Color::WHITE}},
        Color::BLUE, MENU_WIDTH);
}

// Score breakdown box.
void showScoreBreakdown(const ScoreBreakdown& score) {
    drawBox("SCORE", {
        {"Altitude points      " + padLeft(std::to_string(score.altitudePoints), 8), Color::WHITE},
        {"Fuel remaining bonus " + padLeft(std::to_string(score.fuelPoints), 8), Color::WHITE},
        {"Payload reward       " + padLeft(std::to_string(score.payloadPoints), 8), Color::WHITE},
        {"Orbit bonus          " + padLeft(std::to_string(score.orbitBonus), 8), Color::WHITE},
        {"Decision points      " + padLeft(std::to_string(score.decisionPoints), 8), Color::WHITE},
        {"Rocket cost penalty  " + padLeft("-" + std::to_string(score.costPenalty), 8), Color::WHITE},
        {"Difficulty multiplier" + padLeft("x" + formatDecimal(score.multiplier, 1), 8), Color::WHITE},
        {"TOTAL SCORE          " + padLeft(formatWithCommas(score.total), 8), Color::GREEN}},
        Color::YELLOW, MENU_WIDTH);
}

// One row of the mission log table.
std::string missionLogRow(std::size_t index, const MissionRecord& r) {
    return padLeft(std::to_string(index), 3) + "  " + padRight(r.date, 17) + padRight(r.director, 13) +
           padRight(r.difficulty, 7) + padRight(r.rocket, 12) + padRight(r.payload, 13) +
           padRight(outcomeLabel(r.outcome), 12) + padLeft(formatDecimal(r.maxAltitudeKm, 1), 7) +
           padLeft(std::to_string(r.score), 8);
}

// One row of the leaderboard table.
std::string leaderboardRow(std::size_t rank, const MissionRecord& r) {
    return padLeft("#" + std::to_string(rank), 4) + "  " + padRight(r.director, 13) +
           padLeft(formatWithCommas(r.score), 7) + "   " + padRight(outcomeLabel(r.outcome), 12) +
           padRight(r.rocket, 12) + padRight(r.payload, 13) + padRight(r.difficulty, 7) +
           r.date.substr(0, 10);
}

// Colour for leaderboard rank: gold, silver, bronze, then white.
const char* rankColor(std::size_t rank) {
    switch (rank) {
        case 1: return Color::YELLOW;
        case 2: return Color::WHITE;
        case 3: return Color::MAGENTA;
        default: return Color::GRAY;
    }
}

// Notes about a missing or damaged save file.
void addFileNotes(std::vector<BoxLine>& lines, const LoadResult& data) {
    if (!data.fileFound) {
        lines.push_back({"No mission file found yet - launch a rocket to create one!", Color::YELLOW});
    } else if (data.records.empty()) {
        lines.push_back({"The mission file has no valid missions yet.", Color::YELLOW});
    }
    if (data.corruptLines > 0) {
        lines.push_back({"Warning: skipped " + std::to_string(data.corruptLines) +
                         " corrupted line(s) in " + MISSIONS_FILE, Color::RED});
    }
}
}  // namespace

// ================================================================ public functions

// Big two-line logo.
void showTitleBanner() {
    static const std::vector<std::string> logo = {
        R"( __  __  ___  ___  ___  ___   ___   _  _ )",
        R"(|  \/  ||_ _|/ __|/ __||_ _| / _ \ | \| |)",
        R"(| |\/| | | | \__ \\__ \ | | | (_) || .` |)",
        R"(|_|  |_||___||___/|___/|___| \___/ |_|\_|)",
        R"(  ___   ___   _  _  _____  ___   ___   _    )",
        R"( / __| / _ \ | \| ||_   _|| _ \ / _ \ | |   )",
        R"(| (__ | (_) || .` |  | |  |   /| (_) || |__ )",
        R"( \___| \___/ |_|\_|  |_|  |_|_\ \___/ |____|)"};
    std::cout << '\n';
    for (std::size_t i = 0; i < logo.size(); ++i) {
        std::cout << (i < logo.size() / 2 ? Color::CYAN : Color::BLUE) << centerText(logo[i], MENU_WIDTH + 2)
                  << Color::RESET << '\n';
    }
    std::cout << Color::YELLOW << centerText("- F L I G H T   D I R E C T O R -", MENU_WIDTH + 2) << Color::RESET
              << "\n\n";
}

// Draw a framed box: "| text |" lines between two borders.
void drawBox(const std::string& title, const std::vector<BoxLine>& lines, const char* borderColor,
             std::size_t width) {
    std::cout << borderColor << titledBorder(title, width) << Color::RESET << '\n';
    for (const BoxLine& line : lines) {
        std::cout << borderColor << "| " << Color::RESET << line.color << padRight(line.text, width - 2)
                  << Color::RESET << borderColor << " |" << Color::RESET << '\n';
    }
    std::cout << borderColor << "+" << std::string(width, '=') << "+" << Color::RESET << '\n';
}

// Numbered menu in a box; returns the chosen option number (1..n).
int showMenu(const std::string& title, const std::vector<std::string>& options) {
    std::vector<BoxLine> lines;
    lines.push_back({"", Color::WHITE});
    for (std::size_t i = 0; i < options.size(); ++i) {
        lines.push_back({"   [" + std::to_string(i + 1) + "]  " + options[i], Color::WHITE});
    }
    lines.push_back({"", Color::WHITE});
    drawBox(title, lines, Color::CYAN, MENU_WIDTH);
    return readInt("Select an option", 1, static_cast<int>(options.size()));
}

// One coloured message line.
void showMessage(const std::string& message, const char* color) {
    std::cout << color << message << Color::RESET << '\n';
}

// Difficulty choices with their effects.
void showDifficultyTable() {
    std::vector<BoxLine> lines = {{" #  LEVEL    EVENT CHANCE  MAX EVENTS  FUEL BURN  RISK  SCORE", Color::GRAY}};
    for (int i = 0; i < DIFFICULTY_COUNT; ++i) {
        const DifficultySettings& d = getDifficulty(i);
        lines.push_back({" " + std::to_string(i + 1) + "  " + padRight(d.name, 9) +
                         padRight(formatDecimal(d.eventChancePerSecond * PERCENT, 1) + "% / s", 14) +
                         padRight(std::to_string(d.maxEvents), 12) +
                         padRight("x" + formatDecimal(d.burnMultiplier, 2), 11) +
                         padRight("x" + formatDecimal(d.riskMultiplier, 1), 6) + "x" + formatDecimal(d.scoreMultiplier, 1),
                         Color::WHITE});
    }
    drawBox("SELECT DIFFICULTY", lines, Color::CYAN, MENU_WIDTH);
}

// Rocket stats table (data comes from the ROCKETS array).
void showRocketTable() {
    std::vector<BoxLine> lines = {{" #  ROCKET       THRUST     FUEL TANK   DRY MASS   COST", Color::GRAY}};
    for (int i = 0; i < ROCKET_COUNT; ++i) {
        const Rocket& r = getRocket(i);
        lines.push_back({" " + std::to_string(i + 1) + "  " + padRight(r.name, 13) +
                         padRight(formatWithCommas(std::lround(r.maxThrustN * KN_PER_N)) + " kN", 11) +
                         padRight(formatWithCommas(std::lround(r.fuelCapacityKg)) + " kg", 12) +
                         padRight(formatWithCommas(std::lround(r.dryMassKg)) + " kg", 11) + "$" +
                         std::to_string(r.costMillions) + "M", Color::WHITE});
        lines.push_back({"    " + r.description, Color::GRAY});
    }
    drawBox("SELECT ROCKET", lines, Color::CYAN, MENU_WIDTH);
}

// Payload table (data comes from the PAYLOADS array).
void showPayloadTable() {
    std::vector<BoxLine> lines = {{" #  PAYLOAD       MASS       REWARD", Color::GRAY}};
    for (int i = 0; i < PAYLOAD_COUNT; ++i) {
        const Payload& p = getPayload(i);
        lines.push_back({" " + std::to_string(i + 1) + "  " + padRight(p.name, 14) +
                         padRight(formatWithCommas(std::lround(p.massKg)) + " kg", 11) +
                         std::to_string(p.rewardPoints) + " pts", Color::WHITE});
        lines.push_back({"    " + p.description, Color::GRAY});
    }
    drawBox("SELECT PAYLOAD", lines, Color::CYAN, MENU_WIDTH);
}

// Tips shown before the player types fuel, thrust and angle.
void showParameterHelp() {
    drawBox("FLIGHT PARAMETERS", {
        {"FUEL LOAD  : more fuel = longer burn, but a heavier rocket.", Color::WHITE},
        {"THRUST     : more thrust = faster climb, but more air stress.", Color::WHITE},
        {"LAUNCH ANGLE: 90 = straight up. Lower angles build orbital", Color::WHITE},
        {"             speed sooner but fly longer through thick air.", Color::WHITE},
        {"Goal: reach " + formatWithCommas(std::lround(ORBIT_ALTITUDE_M / METERS_PER_KM)) + " km at " +
         formatWithCommas(std::lround(ORBIT_VELOCITY_MS)) + " m/s horizontal speed.", Color::GREEN},
        {"Tip : thrust-to-weight must be above 1.0 to leave the pad.", Color::YELLOW}},
        Color::CYAN, MENU_WIDTH);
}

// Final check before launch, including the liftoff thrust-to-weight ratio.
void showLaunchSummary(const LaunchConfig& c) {
    const double twr = liftoffThrustToWeight(c.rocket, c.payload, c.fuelPercent, c.thrustPercent);
    const char* twrColor = twr < 1.0 ? Color::RED : (twr < TWR_SAFE ? Color::YELLOW : Color::GREEN);
    drawBox("LAUNCH SUMMARY", {
        {"Flight director : " + c.directorName, Color::WHITE},
        {"Difficulty      : " + c.difficulty.name, Color::WHITE},
        {"Rocket          : " + c.rocket.name + "  ($" + std::to_string(c.rocket.costMillions) + "M)", Color::WHITE},
        {"Payload         : " + c.payload.name + "  (" + formatWithCommas(std::lround(c.payload.massKg)) + " kg)", Color::WHITE},
        {"Fuel load       : " + std::to_string(c.fuelPercent) + "%  (" +
         formatWithCommas(std::lround(startingFuelKg(c.rocket, c.fuelPercent))) + " kg)", Color::WHITE},
        {"Thrust          : " + std::to_string(c.thrustPercent) + "%", Color::WHITE},
        {"Launch angle    : " + std::to_string(c.launchAngleDeg) + " deg", Color::WHITE},
        {"Liftoff T/W     : " + formatDecimal(twr, 2) + (twr < 1.0 ? "  TOO HEAVY - will not lift off!" : ""), twrColor}},
        Color::CYAN, MENU_WIDTH);
}

// T-3, T-2, T-1, IGNITION.
void showCountdown(bool fastMode) {
    clearScreen();
    std::cout << "\n\n";
    for (int t = COUNTDOWN_START; t > 0; --t) {
        std::cout << Color::YELLOW << centerText("T - " + std::to_string(t), MENU_WIDTH) << Color::RESET << "\n\n"
                  << std::flush;
        sleepMs(fastMode ? 0 : COUNTDOWN_STEP_MS);
    }
    std::cout << Color::RED << Color::BOLD << centerText("*** IGNITION ***", MENU_WIDTH) << Color::RESET << '\n'
              << std::flush;
    sleepMs(fastMode ? 0 : COUNTDOWN_STEP_MS);
}

// Build the whole frame in one string and print it once, overwriting the previous frame.
void renderFlightFrame(const FlightState& state, const LaunchConfig& config) {
    SkyGrid sky = makeEmptySky();
    drawBackground(sky, state.altitudeM);
    drawGround(sky, state.altitudeM);
    drawRocket(sky, state);
    const std::vector<std::string> panel = buildPanel(state, config);
    const std::string edge = paint("|", Color::BLUE);

    std::string frame = "\x1b[H" + fullBorder() + EOL;
    frame += edge + headerLine(state, config) + edge + EOL;
    frame += splitBorder() + EOL;
    for (int row = 0; row < SKY_ROWS; ++row) {
        frame += edge + renderSkyRow(sky, row) + edge + panel[static_cast<std::size_t>(row)] + edge + EOL;
    }
    frame += splitBorder() + EOL;
    frame += edge + paint(padRight(" > " + state.lastMessage, FRAME_INNER), Color::YELLOW) + edge + EOL;
    frame += fullBorder() + EOL;
    std::cout << frame << std::flush;
}

// Pause the flight, describe the event and ask for a decision.
int showEventCard(const EventCard& card, const FlightState& s, const LaunchConfig& c) {
    clearScreen();
    showCursor();
    std::vector<BoxLine> lines = {
        {"T+" + formatClock(s.timeSec) + "   ALT " + formatDecimal(s.altitudeM / METERS_PER_KM, 1) + " km   SPEED " +
         formatWithCommas(std::lround(speedOf(s))) + " m/s   FUEL " + formatDecimal(fuelPercentLeft(s, c.rocket), 0) + "%",
         Color::GRAY},
        {"", Color::WHITE}};
    for (const std::string& text : card.lines) lines.push_back({text, Color::WHITE});
    lines.push_back({"", Color::WHITE});
    for (std::size_t i = 0; i < card.options.size(); ++i) {
        lines.push_back({"[" + std::to_string(i + 1) + "] " + card.options[i], Color::CYAN});
    }
    std::cout << '\n';
    drawBox("!! " + card.title + " !!", lines, card.color, MENU_WIDTH + 6);
    return readInt("Your call, Flight Director", 1, static_cast<int>(card.options.size()));
}

// Show what happened after the decision.
void showEventResult(const std::string& message, const char* color) {
    std::cout << '\n' << color << "  >> " << message << Color::RESET << "\n\n";
    waitForEnter();
}

// Ending art, flight report and score.
void showEnding(const FlightState& state, const LaunchConfig& config, const ScoreBreakdown& score) {
    clearScreen();
    std::cout << '\n';
    printEndingArt(state.outcome);
    std::cout << '\n' << Color::BOLD << outcomeColor(state.outcome)
              << centerText("=====  " + std::string(outcomeTitle(state.outcome)) + "  =====", MENU_WIDTH + 2)
              << Color::RESET << "\n\n";
    showFlightStats(state, config);
    showScoreBreakdown(score);
}

// Every saved mission in file order.
void showMissionLog(const LoadResult& data) {
    std::vector<BoxLine> lines = {{"  #  DATE             DIRECTOR     LEVEL  ROCKET      PAYLOAD      OUTCOME     ALT km   SCORE",
                                   Color::GRAY}};
    for (std::size_t i = 0; i < data.records.size(); ++i) {
        const MissionRecord& r = data.records[i];
        lines.push_back({missionLogRow(i + 1, r), outcomeColor(r.outcome)});
    }
    addFileNotes(lines, data);
    std::cout << '\n';
    drawBox("MISSION LOG (" + std::to_string(data.records.size()) + " missions)", lines, Color::CYAN, TABLE_WIDTH);
}

// Top 10 missions by score.
void showLeaderboard(const LoadResult& data) {
    const std::vector<MissionRecord> best = topMissions(data.records, LEADERBOARD_SIZE);
    std::vector<BoxLine> lines = {{"RANK  DIRECTOR        SCORE   OUTCOME     ROCKET      PAYLOAD      LEVEL  DATE",
                                   Color::GRAY}};
    for (std::size_t i = 0; i < best.size(); ++i) {
        lines.push_back({leaderboardRow(i + 1, best[i]), rankColor(i + 1)});
    }
    addFileNotes(lines, data);
    std::cout << '\n';
    drawBox("LEADERBOARD - TOP " + std::to_string(LEADERBOARD_SIZE), lines, Color::YELLOW, BOARD_WIDTH);
}

// Rules of the game.
void showHowToPlay() {
    drawBox("HOW TO PLAY", {
        {"You are the Flight Director. Get the payload into orbit!", Color::GREEN},
        {"", Color::WHITE},
        {"1. Pick a difficulty, a rocket and a payload.", Color::WHITE},
        {"   Big rockets lift heavy payloads but cost more (score penalty).", Color::GRAY},
        {"2. Set fuel load (10-100%), thrust (50-100%), angle (45-90 deg).", Color::WHITE},
        {"   Thrust-to-weight must be above 1.0 or you never leave the pad.", Color::GRAY},
        {"3. Watch the launch. The rocket flies straight up past the tower,", Color::WHITE},
        {"   then tilts from your launch angle towards horizontal.", Color::GRAY},
        {"4. ORBIT = altitude 120 km AND horizontal speed 2,400 m/s.", Color::WHITE},
        {"5. Random events pause the flight. Choose wisely: risky choices", Color::WHITE},
        {"   score more but can destroy the rocket.", Color::GRAY},
        {"", Color::WHITE},
        {"Outcomes: ORBIT REACHED | OUT OF FUEL | CRASHED | ABORTED", Color::YELLOW},
        {"Watch AIR STRESS: above 100% the airframe breaks (Max-Q).", Color::RED},
        {"Too shallow an angle = thick air = breakup. Too steep = no", Color::RED},
        {"orbital speed. Most rockets like 65-85 degrees.", Color::RED},
        {"", Color::WHITE},
        {"Score = altitude + fuel left + payload + orbit bonus", Color::WHITE},
        {"        + decisions - rocket cost, times difficulty multiplier.", Color::WHITE}},
        Color::CYAN, MENU_WIDTH + 4);
}

// Farewell message.
void showGoodbye() {
    std::cout << Color::GREEN << "\n  Thank you, Flight Director. Mission Control signing off. o7\n\n" << Color::RESET;
}
