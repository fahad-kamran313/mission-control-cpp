// utils.cpp - Implementation of terminal helpers, input validation and formatting.
#include "utils.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <thread>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#endif

namespace {
constexpr std::size_t MAX_INT_DIGITS = 9;   // keeps every accepted number inside int range
constexpr std::size_t DATE_BUFFER_SIZE = 32;
constexpr char BAR_FILLED = '#';
constexpr char BAR_EMPTY = '-';

// Print a red validation message under the prompt.
void printInputError(const std::string& message) {
    std::cout << Color::RED << "  ! " << message << Color::RESET << '\n';
}

// A name character is valid if it cannot break the CSV file.
bool isValidNameChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == ' ' || c == '-' || c == '_';
}
}  // namespace

// ---------------------------------------------------------------- terminal

// Enable ANSI escape sequences. Windows 10+ needs ENABLE_VIRTUAL_TERMINAL_PROCESSING.
bool enableAnsiTerminal() {
#ifdef _WIN32
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (output == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD mode = 0;
    if (!GetConsoleMode(output, &mode)) {
        return false;  // output is redirected to a file or pipe
    }
    return SetConsoleMode(output, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
#else
    return true;  // Linux / macOS terminals support ANSI natively
#endif
}

// Reset colours and make the cursor visible (also registered with atexit).
void restoreTerminal() {
    std::cout << Color::RESET << "\x1b[?25h" << std::flush;
}

// Clear screen: ESC[2J clears, ESC[H moves cursor to row 1, column 1.
void clearScreen() {
    std::cout << "\x1b[2J\x1b[H" << std::flush;
}

// Move to the top-left so the next frame overwrites the previous one.
void moveCursorHome() {
    std::cout << "\x1b[H";
}

// Hide the cursor while animating.
void hideCursor() {
    std::cout << "\x1b[?25l";
}

// Show the cursor again.
void showCursor() {
    std::cout << "\x1b[?25h";
}

// Sleep the thread (the CPU is idle, unlike a busy-wait loop).
void sleepMs(int milliseconds) {
    if (milliseconds > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
    }
}

// ---------------------------------------------------------------- input

// Called when stdin is closed (Ctrl+Z / Ctrl+D or end of a piped file).
void exitOnClosedInput() {
    std::cout << '\n' << Color::YELLOW << "Input closed. Exiting Mission Control." << Color::RESET << '\n';
    restoreTerminal();
    std::exit(0);
}

// Read one whole line so stray characters never stay in the buffer.
std::string readLine() {
    std::string line;
    if (!std::getline(std::cin, line)) {
        exitOnClosedInput();
    }
    return line;
}

// Keep asking until the user types a whole number between minValue and maxValue.
int readInt(const std::string& prompt, int minValue, int maxValue) {
    while (true) {
        std::cout << Color::CYAN << prompt << Color::RESET << " [" << minValue << "-" << maxValue
                  << "]: " << std::flush;
        const std::string line = trim(readLine());
        int value = 0;
        if (line.empty()) {
            printInputError("Input cannot be empty.");
        } else if (!parseInt(line, value)) {
            printInputError("Please type a whole number using digits only.");
        } else if (value < minValue || value > maxValue) {
            printInputError("Out of range. Enter a value from " + std::to_string(minValue) + " to " +
                            std::to_string(maxValue) + ".");
        } else {
            return value;
        }
    }
}

// Ask for a name containing only letters, digits, spaces, '-' and '_'.
std::string readName(const std::string& prompt, std::size_t maxLength) {
    while (true) {
        std::cout << Color::CYAN << prompt << Color::RESET << " (max " << maxLength << " chars): "
                  << std::flush;
        const std::string name = trim(readLine());
        if (name.empty()) {
            printInputError("Name cannot be empty.");
        } else if (name.size() > maxLength) {
            printInputError("Name is too long.");
        } else if (!std::all_of(name.begin(), name.end(), isValidNameChar)) {
            printInputError("Use letters, digits, spaces, '-' or '_' only.");
        } else {
            return name;
        }
    }
}

// Pause until the user presses Enter.
void waitForEnter() {
    std::cout << Color::GRAY << "Press Enter to continue..." << Color::RESET << std::flush;
    readLine();
}

// ---------------------------------------------------------------- parsing

// Remove leading and trailing whitespace.
std::string trim(const std::string& text) {
    const std::string spaces = " \t\r\n";
    const std::size_t first = text.find_first_not_of(spaces);
    if (first == std::string::npos) {
        return "";
    }
    const std::size_t last = text.find_last_not_of(spaces);
    return text.substr(first, last - first + 1);
}

// Accept an optional sign followed by 1..9 digits and nothing else ("12abc" is rejected).
bool parseInt(const std::string& text, int& out) {
    const std::string s = trim(text);
    const std::size_t start = (!s.empty() && (s[0] == '-' || s[0] == '+')) ? 1 : 0;
    const std::size_t digits = s.size() - start;
    if (digits == 0 || digits > MAX_INT_DIGITS) {
        return false;
    }
    for (std::size_t i = start; i < s.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) {
            return false;
        }
    }
    out = std::stoi(s);  // safe: at most 9 digits always fits in int
    return true;
}

// Accept a finite decimal number with no trailing junk.
bool parseDouble(const std::string& text, double& out) {
    std::istringstream stream(trim(text));
    double value = 0.0;
    if (!(stream >> value)) {
        return false;
    }
    stream >> std::ws;
    if (!stream.eof() || !std::isfinite(value)) {
        return false;
    }
    out = value;
    return true;
}

// ---------------------------------------------------------------- formatting

// Left-align text in a field of the given width (cuts text that is too long).
std::string padRight(const std::string& text, std::size_t width) {
    if (text.size() >= width) {
        return text.substr(0, width);
    }
    return text + std::string(width - text.size(), ' ');
}

// Right-align text in a field of the given width.
std::string padLeft(const std::string& text, std::size_t width) {
    if (text.size() >= width) {
        return text.substr(0, width);
    }
    return std::string(width - text.size(), ' ') + text;
}

// Centre text in a field of the given width.
std::string centerText(const std::string& text, std::size_t width) {
    if (text.size() >= width) {
        return text.substr(0, width);
    }
    const std::size_t left = (width - text.size()) / 2;
    return std::string(left, ' ') + text + std::string(width - text.size() - left, ' ');
}

// Insert thousands separators.
std::string formatWithCommas(long long value) {
    const bool negative = value < 0;
    std::string digits = std::to_string(negative ? -value : value);
    for (int pos = static_cast<int>(digits.size()) - 3; pos > 0; pos -= 3) {
        digits.insert(static_cast<std::size_t>(pos), ",");
    }
    return negative ? "-" + digits : digits;
}

// Format a number with a fixed count of decimals.
std::string formatDecimal(double value, int decimals) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(decimals) << value;
    return out.str();
}

// Build a text progress bar; fraction is clamped to 0..1.
std::string makeBar(double fraction, int width) {
    const double clamped = std::min(1.0, std::max(0.0, fraction));
    const int filled = static_cast<int>(std::round(clamped * width));
    return "[" + std::string(static_cast<std::size_t>(filled), BAR_FILLED) +
           std::string(static_cast<std::size_t>(width - filled), BAR_EMPTY) + "]";
}

// Current local date and time, using the thread-safe localtime variant per platform.
std::string currentDateTime() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char buffer[DATE_BUFFER_SIZE];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M", &local);
    return buffer;
}

// ---------------------------------------------------------------- random

// Seed the engine once; the same seed always replays the same flight.
Random::Random(unsigned int seed) : engine(seed) {}

// Return true with the given probability.
bool Random::chance(double probability) {
    const double p = std::min(1.0, std::max(0.0, probability));
    std::bernoulli_distribution distribution(p);
    return distribution(engine);
}

// Uniform whole number between minValue and maxValue (inclusive).
int Random::range(int minValue, int maxValue) {
    std::uniform_int_distribution<int> distribution(minValue, maxValue);
    return distribution(engine);
}
