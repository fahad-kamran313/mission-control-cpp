// storage.cpp - CSV file handling for the mission log and leaderboard.
#include "storage.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>

#include "utils.h"

namespace {
// Column positions in the CSV file.
enum Field { F_DATE, F_DIRECTOR, F_DIFFICULTY, F_ROCKET, F_PAYLOAD, F_OUTCOME,
             F_ALTITUDE, F_SPEED, F_FUEL, F_TIME, F_SCORE, FIELD_COUNT };
constexpr std::size_t TEXT_FIELD_COUNT = F_ALTITUDE;  // the first six columns are text
constexpr char SEPARATOR = ',';
constexpr int ALTITUDE_DECIMALS = 1;
constexpr int SPEED_DECIMALS = 0;
const std::string CSV_HEADER =
    "date,director,difficulty,rocket,payload,outcome,max_altitude_km,max_speed_ms,fuel_left_pct,"
    "flight_time_s,score";

// Split one CSV line at every comma (our fields never contain commas).
std::vector<std::string> splitLine(const std::string& line) {
    std::vector<std::string> fields;
    std::stringstream stream(line);
    std::string field;
    while (std::getline(stream, field, SEPARATOR)) {
        fields.push_back(trim(field));
    }
    if (!line.empty() && line.back() == SEPARATOR) {
        fields.push_back("");  // getline drops a trailing empty field
    }
    return fields;
}

// Only the four known outcome codes are accepted.
bool isKnownOutcome(const std::string& code) {
    return code == "ORBIT" || code == "OUT_OF_FUEL" || code == "CRASHED" || code == "ABORTED";
}

// True if none of the text fields is empty.
bool textFieldsPresent(const std::vector<std::string>& fields) {
    for (std::size_t i = 0; i < TEXT_FIELD_COUNT; ++i) {
        if (fields[i].empty()) {
            return false;
        }
    }
    return true;
}

// Convert one CSV line into a record; returns false if anything looks wrong.
bool parseRecord(const std::string& line, MissionRecord& record) {
    const std::vector<std::string> f = splitLine(line);
    if (f.size() != FIELD_COUNT || !textFieldsPresent(f) || !isKnownOutcome(f[F_OUTCOME])) {
        return false;
    }
    record.date = f[F_DATE];
    record.director = f[F_DIRECTOR];
    record.difficulty = f[F_DIFFICULTY];
    record.rocket = f[F_ROCKET];
    record.payload = f[F_PAYLOAD];
    record.outcome = f[F_OUTCOME];
    const bool numbersOk =
        parseDouble(f[F_ALTITUDE], record.maxAltitudeKm) && parseDouble(f[F_SPEED], record.maxSpeedMs) &&
        parseInt(f[F_FUEL], record.fuelLeftPercent) && parseInt(f[F_TIME], record.flightTimeSec) &&
        parseInt(f[F_SCORE], record.score);
    return numbersOk && record.score >= 0 && record.maxAltitudeKm >= 0.0;
}

// Build the CSV text for one record.
std::string formatRecord(const MissionRecord& r) {
    std::ostringstream out;
    out << r.date << SEPARATOR << r.director << SEPARATOR << r.difficulty << SEPARATOR << r.rocket
        << SEPARATOR << r.payload << SEPARATOR << r.outcome << SEPARATOR
        << formatDecimal(r.maxAltitudeKm, ALTITUDE_DECIMALS) << SEPARATOR
        << formatDecimal(r.maxSpeedMs, SPEED_DECIMALS) << SEPARATOR << r.fuelLeftPercent << SEPARATOR
        << r.flightTimeSec << SEPARATOR << r.score;
    return out.str();
}

// True if the file is missing or has no content yet (so it needs a header).
bool needsHeader() {
    std::error_code error;
    return !std::filesystem::exists(MISSIONS_FILE, error) ||
           std::filesystem::file_size(MISSIONS_FILE, error) == 0 || error;
}

// Sort helper: higher score first.
bool higherScore(const MissionRecord& a, const MissionRecord& b) {
    return a.score > b.score;
}
}  // namespace

// Append one mission to the CSV file, creating the folder and header when needed.
bool saveMission(const MissionRecord& record) {
    std::error_code error;
    std::filesystem::create_directories(DATA_DIRECTORY, error);
    const bool writeHeader = needsHeader();
    std::ofstream file(MISSIONS_FILE, std::ios::app);
    if (!file) {
        return false;
    }
    if (writeHeader) {
        file << CSV_HEADER << '\n';
    }
    file << formatRecord(record) << '\n';
    return static_cast<bool>(file);
}

// Read all missions. Missing file -> empty result; bad lines are counted and skipped.
LoadResult loadMissions() {
    LoadResult result;
    std::ifstream file(MISSIONS_FILE);
    if (!file) {
        return result;
    }
    result.fileFound = true;
    std::string line;
    while (std::getline(file, line)) {
        line = trim(line);
        if (line.empty() || line == CSV_HEADER) {
            continue;
        }
        MissionRecord record;
        if (parseRecord(line, record)) {
            result.records.push_back(record);
        } else {
            ++result.corruptLines;
        }
    }
    return result;
}

// Copy the records, sort by score (ties keep file order) and keep the best 'count'.
std::vector<MissionRecord> topMissions(const std::vector<MissionRecord>& records, std::size_t count) {
    std::vector<MissionRecord> sorted = records;
    std::stable_sort(sorted.begin(), sorted.end(), higherScore);
    if (sorted.size() > count) {
        sorted.resize(count);
    }
    return sorted;
}
