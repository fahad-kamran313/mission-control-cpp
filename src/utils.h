// utils.h - Terminal control, safe input, text formatting and random numbers.
#ifndef UTILS_H
#define UTILS_H

#include <random>
#include <string>

// ANSI escape codes for coloured text.
namespace Color {
constexpr const char* RESET = "\x1b[0m";
constexpr const char* BOLD = "\x1b[1m";
constexpr const char* RED = "\x1b[91m";
constexpr const char* GREEN = "\x1b[92m";
constexpr const char* YELLOW = "\x1b[93m";
constexpr const char* BLUE = "\x1b[94m";
constexpr const char* MAGENTA = "\x1b[95m";
constexpr const char* CYAN = "\x1b[96m";
constexpr const char* WHITE = "\x1b[97m";
constexpr const char* GRAY = "\x1b[90m";
}  // namespace Color

// ---------- Terminal control ----------
bool enableAnsiTerminal();          // Turn on ANSI escape processing (needed on Windows).
void restoreTerminal();             // Reset colours and show the cursor again.
void clearScreen();                 // Clear the whole screen and move the cursor home.
void moveCursorHome();              // Move the cursor to the top-left corner.
void hideCursor();                  // Hide the blinking cursor (used during animation).
void showCursor();                  // Show the cursor again.
void sleepMs(int milliseconds);     // Pause the program without busy-waiting.

// ---------- Safe input ----------
[[noreturn]] void exitOnClosedInput();                          // Clean exit when stdin closes.
std::string readLine();                                          // Read one full line (exits on EOF).
int readInt(const std::string& prompt, int minValue, int maxValue); // Ask until a valid number is typed.
std::string readName(const std::string& prompt, std::size_t maxLength); // Ask for a CSV-safe name.
void waitForEnter();                                             // "Press Enter to continue".

// ---------- Parsing ----------
std::string trim(const std::string& text);              // Remove spaces at both ends.
bool parseInt(const std::string& text, int& out);       // Strict whole-number parse.
bool parseDouble(const std::string& text, double& out); // Strict decimal-number parse.

// ---------- Formatting ----------
std::string padRight(const std::string& text, std::size_t width);  // Left-align in a field.
std::string padLeft(const std::string& text, std::size_t width);   // Right-align in a field.
std::string centerText(const std::string& text, std::size_t width); // Centre in a field.
std::string formatWithCommas(long long value);                     // 1234567 -> "1,234,567".
std::string formatDecimal(double value, int decimals);             // Fixed decimal places.
std::string makeBar(double fraction, int width);                   // "[#####-----]" progress bar.
std::string currentDateTime();                                      // "YYYY-MM-DD HH:MM".

// Small wrapper around the Mersenne Twister engine from <random>.
class Random {
public:
    explicit Random(unsigned int seed);
    bool chance(double probability);       // true with the given probability (0..1)
    int range(int minValue, int maxValue); // uniform whole number in [min, max]

private:
    std::mt19937 engine;
};

#endif
