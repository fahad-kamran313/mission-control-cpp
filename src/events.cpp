// events.cpp - Random in-flight events, player choices and risk resolution.
#include "events.h"

#include <algorithm>
#include <vector>

#include "ui.h"

namespace {
// ---------- Event timing and altitude gates ----------
constexpr int MIN_EVENT_TIME_SEC = 8;
constexpr int EVENT_COOLDOWN_SEC = 22;
constexpr double MIN_EVENT_ALTITUDE_M = 800.0;
constexpr double WEATHER_MAX_ALTITUDE_M = 18000.0;
constexpr double SOLAR_MIN_ALTITUDE_M = 20000.0;
constexpr double MIN_FUEL_FOR_EVENT_KG = 50.0;

// ---------- Event tuning constants ----------
constexpr double ENGINE_CAP_FACTOR = 0.78;
constexpr double ENGINE_EXPLODE_RISK = 0.35;
constexpr double SEAL_FUEL_LOSS_FRACTION = 0.12;
constexpr double LEAK_BURN_FRACTION = 0.18;
constexpr double WEATHER_DRAG_FACTOR = 1.45;
constexpr int WEATHER_DRAG_TICKS = 20;
constexpr double WEATHER_THROTTLE_FACTOR = 0.78;
constexpr int WEATHER_THROTTLE_TICKS = 18;
constexpr double WEATHER_CRASH_RISK = 0.32;
constexpr double SHIELD_THROTTLE_FACTOR = 0.84;
constexpr int SHIELD_TICKS = 20;
constexpr double FLARE_DAMAGE_RISK = 0.55;
constexpr double TAILWIND_SPEED_BOOST_MS = 120.0;
constexpr double TAILWIND_BURN_FACTOR = 0.72;
constexpr int TAILWIND_BURN_TICKS = 25;

// ---------- Decision point rewards ----------
constexpr int PTS_SAFE_ACTION = 80;
constexpr int PTS_CAUTIOUS_ACTION = 100;
constexpr int PTS_BOLD_SUCCESS = 200;
constexpr int PTS_PUNCH_SUCCESS = 180;
constexpr int PTS_FLARE_LUCKY = 140;
constexpr int PTS_FLARE_DAMAGED = -60;
constexpr int PTS_ABORT_CALL = 40;
constexpr int PTS_TAILWIND_SAVE = 120;

// ---------- Option numbers ----------
constexpr int OPTION_ONE = 1;
constexpr int OPTION_TWO = 2;

// Build a list of events that make physical sense at the current altitude.
std::vector<EventType> eligibleEvents(const FlightState& state) {
    std::vector<EventType> pool = {EventType::EngineFault, EventType::FuelLeak, EventType::Tailwind};
    if (state.altitudeM <= WEATHER_MAX_ALTITUDE_M) {
        pool.push_back(EventType::BadWeather);
    }
    if (state.altitudeM >= SOLAR_MIN_ALTITUDE_M) {
        pool.push_back(EventType::SolarFlare);
    }
    return pool;
}

// Engine fault: cap thrust, gamble on full power, or abort.
void handleEngineFault(FlightState& state, const LaunchConfig& config, Random& rng) {
    const EventCard card{
        "ENGINE CHAMBER PRESSURE ANOMALY",
        Color::RED,
        {"Turbopump vibration spike on Engine #2!", "Chamber pressure is oscillating dangerously."},
        {"Shut down faulty engine (thrust capped at 78%, safe)",
         "Push through at full power (high score, risk of explosion)",
         "Trigger launch abort system (end flight safely)"}};
    const int choice = showEventCard(card, state, config);
    if (choice == OPTION_ONE) {
        state.mods.thrustCap = std::min(state.mods.thrustCap, ENGINE_CAP_FACTOR);
        state.decisionPoints += PTS_SAFE_ACTION;
        state.lastMessage = "Engine #2 shut down. Continuing on remaining engines.";
        showEventResult(state.lastMessage + " (+" + std::to_string(PTS_SAFE_ACTION) + " pts)", Color::YELLOW);
    } else if (choice == OPTION_TWO) {
        if (rng.chance(ENGINE_EXPLODE_RISK * config.difficulty.riskMultiplier)) {
            endFlight(state, Outcome::Crashed, "Engine #2 ruptured and destroyed the vehicle.");
            showEventResult(state.endReason, Color::RED);
        } else {
            state.decisionPoints += PTS_BOLD_SUCCESS;
            state.lastMessage = "Turbopump stabilised! Full thrust maintained.";
            showEventResult(state.lastMessage + " (+" + std::to_string(PTS_BOLD_SUCCESS) + " pts)", Color::GREEN);
        }
    } else {
        state.decisionPoints += PTS_ABORT_CALL;
        endFlight(state, Outcome::Aborted, "Flight Director ordered abort after engine fault.");
        showEventResult(state.endReason, Color::MAGENTA);
    }
}

// Fuel leak: vent/seal a tank section, ignore the leak, or abort.
void handleFuelLeak(FlightState& state, const LaunchConfig& config) {
    const EventCard card{
        "PROPELLANT FEED LINE LEAK",
        Color::YELLOW,
        {"Sensors show a pressure drop in the main propellant manifold.",
         "Fuel is venting overboard."},
        {"Isolate and seal manifold (dumps 12% of remaining fuel now, stops leak)",
         "Keep valves open and burn hard (continuous fuel leak)",
         "Trigger launch abort system"}};
    const int choice = showEventCard(card, state, config);
    if (choice == OPTION_ONE) {
        state.fuelKg *= (1.0 - SEAL_FUEL_LOSS_FRACTION);
        state.mods.leakRateKgS = 0.0;
        state.decisionPoints += PTS_SAFE_ACTION;
        state.lastMessage = "Manifold sealed. Leak stopped after fuel dump.";
        showEventResult(state.lastMessage + " (+" + std::to_string(PTS_SAFE_ACTION) + " pts)", Color::GREEN);
    } else if (choice == OPTION_TWO) {
        state.mods.leakRateKgS += config.rocket.burnRateKgS * LEAK_BURN_FRACTION;
        state.lastMessage = "Continuing flight with active propellant leak!";
        showEventResult(state.lastMessage, Color::YELLOW);
    } else {
        state.decisionPoints += PTS_ABORT_CALL;
        endFlight(state, Outcome::Aborted, "Flight Director aborted due to propellant leak.");
        showEventResult(state.endReason, Color::MAGENTA);
    }
}

// Bad weather in the lower atmosphere: extra drag, throttle back, or gamble.
void handleBadWeather(FlightState& state, const LaunchConfig& config, Random& rng) {
    const EventCard card{
        "SEVERE UPPER-AIR WIND SHEAR",
        Color::YELLOW,
        {"Violent crosswinds and storm cells ahead in the ascent corridor.",
         "Aerodynamic loads are climbing rapidly."},
        {"Hold course and ride out turbulence (+45% drag for 20s)",
         "Throttle back through the shear layer (78% thrust for 18s, safe)",
         "Punch through at full power (risk of structural breakup)"}};
    const int choice = showEventCard(card, state, config);
    if (choice == OPTION_ONE) {
        state.mods.dragMultiplier = WEATHER_DRAG_FACTOR;
        state.mods.dragTicksLeft = WEATHER_DRAG_TICKS;
        state.decisionPoints += PTS_SAFE_ACTION;
        state.lastMessage = "Holding course through heavy turbulence.";
        showEventResult(state.lastMessage + " (+" + std::to_string(PTS_SAFE_ACTION) + " pts)", Color::YELLOW);
    } else if (choice == OPTION_TWO) {
        state.mods.tempThrustMultiplier = WEATHER_THROTTLE_FACTOR;
        state.mods.thrustTicksLeft = WEATHER_THROTTLE_TICKS;
        state.decisionPoints += PTS_CAUTIOUS_ACTION;
        state.lastMessage = "Throttled back safely through wind shear.";
        showEventResult(state.lastMessage + " (+" + std::to_string(PTS_CAUTIOUS_ACTION) + " pts)", Color::GREEN);
    } else if (rng.chance(WEATHER_CRASH_RISK * config.difficulty.riskMultiplier)) {
        endFlight(state, Outcome::Crashed, "Wind shear snapped the airframe at full throttle.");
        showEventResult(state.endReason, Color::RED);
    } else {
        state.decisionPoints += PTS_PUNCH_SUCCESS;
        state.lastMessage = "Punched straight through the storm cell!";
        showEventResult(state.lastMessage + " (+" + std::to_string(PTS_PUNCH_SUCCESS) + " pts)", Color::GREEN);
    }
}

// Solar flare in the upper atmosphere / space: shield payload or risk radiation damage.
void handleSolarFlare(FlightState& state, const LaunchConfig& config, Random& rng) {
    const EventCard card{
        "SOLAR FLARE RADIATION BURST",
        Color::MAGENTA,
        {"Space weather desk reports an X-class solar proton burst!",
         "Payload electronics are exposed to high radiation."},
        {"Divert alternator power to payload shields (84% thrust for 20s)",
         "Keep full power on guidance & engines (risk 50% payload reward loss)"}};
    const int choice = showEventCard(card, state, config);
    if (choice == OPTION_ONE) {
        state.mods.tempThrustMultiplier = SHIELD_THROTTLE_FACTOR;
        state.mods.thrustTicksLeft = SHIELD_TICKS;
        state.decisionPoints += PTS_CAUTIOUS_ACTION;
        state.lastMessage = "Payload shields energised. Instruments healthy.";
        showEventResult(state.lastMessage + " (+" + std::to_string(PTS_CAUTIOUS_ACTION) + " pts)", Color::GREEN);
    } else if (rng.chance(FLARE_DAMAGE_RISK * config.difficulty.riskMultiplier)) {
        state.mods.payloadDamaged = true;
        state.decisionPoints += PTS_FLARE_DAMAGED;
        state.lastMessage = "Radiation damaged payload sensors! Reward halved.";
        showEventResult(state.lastMessage + " (" + std::to_string(PTS_FLARE_DAMAGED) + " pts)", Color::RED);
    } else {
        state.decisionPoints += PTS_FLARE_LUCKY;
        state.lastMessage = "Radiation burst missed critical payload circuits!";
        showEventResult(state.lastMessage + " (+" + std::to_string(PTS_FLARE_LUCKY) + " pts)", Color::GREEN);
    }
}

// Favourable high-altitude tailwind: take free speed or save fuel.
void handleTailwind(FlightState& state, const LaunchConfig& config) {
    const EventCard card{
        "FAVOURABLE JETSTREAM TAILWIND",
        Color::GREEN,
        {"Upper-atmosphere telemetry shows a clean downrange tailwind!",
         "We can ride it for extra orbital velocity or save propellant."},
        {"Surf the tailwind (+120 m/s horizontal velocity boost)",
         "Throttle back to conserve fuel (-28% fuel burn for 25s)"}};
    const int choice = showEventCard(card, state, config);
    if (choice == OPTION_ONE) {
        state.velocityXMs += TAILWIND_SPEED_BOOST_MS;
        state.decisionPoints += PTS_CAUTIOUS_ACTION;
        state.lastMessage = "Tailwind boost! Horizontal velocity jumped by +120 m/s.";
        showEventResult(state.lastMessage + " (+" + std::to_string(PTS_CAUTIOUS_ACTION) + " pts)", Color::GREEN);
    } else {
        state.mods.burnMultiplier = TAILWIND_BURN_FACTOR;
        state.mods.burnTicksLeft = TAILWIND_BURN_TICKS;
        state.decisionPoints += PTS_TAILWIND_SAVE;
        state.lastMessage = "Mixture leaned out - burning 28% less fuel for 25s.";
        showEventResult(state.lastMessage + " (+" + std::to_string(PTS_TAILWIND_SAVE) + " pts)", Color::GREEN);
    }
}
}  // namespace

// Check cooldowns and roll whether a random event occurs on this tick.
bool maybeTriggerEvent(FlightState& state, const LaunchConfig& config, Random& rng) {
    if (state.outcome != Outcome::InFlight || !state.liftedOff) {
        return false;
    }
    if (state.timeSec < MIN_EVENT_TIME_SEC || state.altitudeM < MIN_EVENT_ALTITUDE_M ||
        state.fuelKg < MIN_FUEL_FOR_EVENT_KG) {
        return false;
    }
    if (state.eventsTriggered >= config.difficulty.maxEvents ||
        (state.lastEventTime > 0 && state.timeSec - state.lastEventTime < EVENT_COOLDOWN_SEC)) {
        return false;
    }
    if (!rng.chance(config.difficulty.eventChancePerSecond)) {
        return false;
    }
    const std::vector<EventType> pool = eligibleEvents(state);
    const EventType chosen = pool[static_cast<std::size_t>(rng.range(0, static_cast<int>(pool.size()) - 1))];
    ++state.eventsTriggered;
    state.lastEventTime = state.timeSec;
    runEvent(chosen, state, config, rng);
    return true;
}

// Dispatch one event by its type.
void runEvent(EventType type, FlightState& state, const LaunchConfig& config, Random& rng) {
    switch (type) {
        case EventType::EngineFault: handleEngineFault(state, config, rng); break;
        case EventType::FuelLeak: handleFuelLeak(state, config); break;
        case EventType::BadWeather: handleBadWeather(state, config, rng); break;
        case EventType::SolarFlare: handleSolarFlare(state, config, rng); break;
        case EventType::Tailwind: handleTailwind(state, config); break;
    }
}
