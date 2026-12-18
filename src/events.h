// events.h - Random in-flight events that pause the simulation and ask for a decision.
#ifndef EVENTS_H
#define EVENTS_H

#include "physics.h"
#include "rocket.h"
#include "utils.h"

// The five kinds of random event.
enum class EventType { EngineFault, FuelLeak, BadWeather, SolarFlare, Tailwind };

constexpr int EVENT_TYPE_COUNT = 5;

// Roll the dice for this tick; if an event fires, run it and return true (screen needs a redraw).
bool maybeTriggerEvent(FlightState& state, const LaunchConfig& config, Random& rng);

// Run one specific event (used by maybeTriggerEvent).
void runEvent(EventType type, FlightState& state, const LaunchConfig& config, Random& rng);

#endif
