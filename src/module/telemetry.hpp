#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <stdexcept>

/*
 * telemetry.hpp
 * -------------
 * A simple telemetry packet parser — the "Device Under Test" (DUT)
 * in our test sequence.
 *
 * This models the kind of module you would find in a satellite ground
 * station or aerospace embedded system: it receives raw binary packets
 * over a serial link and parses them into structured data.
 *
 * Packet format (12 bytes):
 *  [0]     : sync byte       (must be 0xAA)
 *  [1]     : packet ID       (0x01 = telemetry)
 *  [2-3]   : sequence number (uint16, big-endian)
 *  [4-5]   : voltage_raw     (uint16, big-endian) → divide by 1000.0 → Volts
 *  [6-7]   : temperature_raw (int16,  big-endian) → divide by 100.0  → °C
 *  [8-9]   : signal_rssi     (int16,  big-endian) → divide by 10.0   → dBm
 *  [10]    : status flags    (bitfield)
 *  [11]    : checksum        (XOR of bytes 0-10)
 *
 * The test sequence will verify:
 *  - Checksum integrity
 *  - Sync byte validity
 *  - Voltage within safe operating range
 *  - Temperature within safe operating range
 *  - RSSI above minimum threshold
 *  - Status flags in expected state
 */

struct TelemetryPacket {
    uint16_t sequence_number;
    double   voltage_v;       // Volts
    double   temperature_c;   // Celsius
    double   rssi_dbm;        // dBm (signal strength)
    uint8_t  status_flags;
};

class TelemetryParser {
public:
    // Parse a raw byte buffer into a TelemetryPacket.
    // Throws std::runtime_error if the packet is malformed.
    static TelemetryPacket parse(const std::vector<uint8_t>& raw);

    // Verify checksum. Returns true if valid.
    static bool verify_checksum(const std::vector<uint8_t>& raw);

    // Build a valid test packet with known values (used in tests)
    static std::vector<uint8_t> make_test_packet(
        uint16_t seq,
        double   voltage_v,
        double   temperature_c,
        double   rssi_dbm,
        uint8_t  status_flags = 0x01
    );
};