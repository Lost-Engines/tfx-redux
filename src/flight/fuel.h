#pragma once

#include "flight/aircraft.h"

namespace tfx::flight {

// Total fuel flow for both engines. A healthy pair has an availability of 1.
double fuel_flow_kg_per_second(player_aircraft aircraft, float throttle, unsigned int afterburner,
    double engine_availability, double altitude_km);

} // namespace tfx::flight
