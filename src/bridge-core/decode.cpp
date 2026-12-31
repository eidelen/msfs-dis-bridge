#include "Decode.h"
#include "MappingConfig.h"
#include <dis6/EntityStatePdu.h>
#include <dis6/utils/DataStream.h>
#include <stdexcept>

Decode::Decode(MappingConfig& config)
    : config_(config)
{}

FlightData Decode::decodePacket(const std::vector<uint8_t>& buffer) {
    // DIS 6 Entity State has a 144-byte base and 16 bytes per articulation.
    // PduFactory::createPdu(const char*) assumes a 1500-byte buffer.
    if (buffer.size() < 144 || buffer[2] != 1)
        throw std::invalid_argument("Expected an Entity State PDU");
    const size_t length = (buffer[8] << 8) | buffer[9];
    if (length != 144u + 16u * buffer[19] || length > buffer.size())
        throw std::invalid_argument("Invalid Entity State PDU length");

    DIS::DataStream stream(reinterpret_cast<const char*>(buffer.data()), length, DIS::BIG);
    DIS::EntityStatePdu pdu;
    pdu.unmarshal(stream);
    return config_.createFlightDataFromEvent(config_.createEventFromPdu(pdu));
}
