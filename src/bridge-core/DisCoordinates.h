#pragma once

#include <dis6/EntityStatePdu.h>
#include "FlightData.h"

namespace DisCoordinates {
void encode(const FlightData& flight, DIS::EntityStatePdu& pdu);
FlightData decode(const DIS::EntityStatePdu& pdu);
}
