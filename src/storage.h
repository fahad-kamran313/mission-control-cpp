// storage.h - Saving and loading mission results (CSV file).
#ifndef STORAGE_H
#define STORAGE_H

#include <cstddef>
#include <string>
#include <vector>

// One line of data/missions.csv.
struct MissionRecord {
    std::string date;
    std::string director;
    std::string difficulty;
    std::string rocket;
    std::string payload;
    std::string outcome;  // ORBIT, OUT_OF_FUEL, CRASHED or ABORTED
    double maxAltitudeKm = 0.0;
    double maxSpeedMs = 0.0;
    int fuelLeftPercent = 0;
    int flightTimeSec = 0;
    int score = 0;
};

// Everything read from the file, plus how healthy the file was.
struct LoadResult {
    std::vector<MissionRecord> records;
    int corruptLines = 0;    // lines that could not be understood (skipped)
    bool fileFound = false;  // false when the file does not exist yet
};

constexpr const char* DATA_DIRECTORY = "data";
constexpr const char* MISSIONS_FILE = "data/missions.csv";
constexpr std::size_t LEADERBOARD_SIZE = 10;

bool saveMission(const MissionRecord& record);  // append one mission; false on failure
LoadResult loadMissions();                      // read every valid mission
std::vector<MissionRecord> topMissions(const std::vector<MissionRecord>& records,
                                       std::size_t count);  // best scores first

#endif
